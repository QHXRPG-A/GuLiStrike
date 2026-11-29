#include "GuLiNetClient.h"
#include "GuLiNetTrace.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace GuLiNet
{
std::map<std::string,std::size_t> ClientWorld::WorkCounts() const
{
    return {{"pending",Pending.size()},{"controlled_intents",PlayerIntents.size()},{"retry",RetryWork.size()},{"active",WorkFlows.size()},
        {"waiting_result",WaitingResults.size()},{"retained",KnownWork.size()},{"deferred_state",DeferredPeerStates.size()},
        {"waiting_result_authority",DeferredPeerReceipts.size()},{"waiting_result_authority_bytes",DeferredPeerReceiptBytes},
        {"publication_messages",PublicationIdentities.size()},{"publication_bytes",PublicationBytes},
        {"command_outbox",CommandOutbox.size()},{"incoming_commands",IncomingCommands.size()},
        {"freeze_requested",FreezeRequested.size()},{"numeric_objects",Numbers.Objects().size()},{"live_objects",Numbers.LiveObjectCount()},
        {"spawn_sources",SpawnWorkOrder.size()},{"pipelined_flight_births",FlightBirthsBehindHead}};
}
std::vector<WorkDiagnostic> ClientWorld::WorkDiagnostics() const
{
    std::vector<WorkDiagnostic> Out;
    auto Add=[&](Id Event,const char* Stage,const TransactionRequest& R)->WorkDiagnostic&
    {
        WorkDiagnostic D;D.Event=Event;D.Stage=Stage;D.Source=R.Header.Object;D.Target=R.Target;
        D.RequestSender=R.Header.Sender;D.RequestOwnerVersion=R.Header.OwnerEpoch;D.RequestAt=R.Header.At;D.StartedAt=R.StartedAt;D.Rule=R.RuleId;
        if (const auto O=Numbers.Objects().find(R.Header.Object);O!=Numbers.Objects().end())
        {
            D.NumericSourceKnown=true;D.NumericSourceLife=O->second.Grant.State;D.NumericSourceAge=O->second.LogicalAge;
            D.NumericSourceOwner=O->second.Grant.Dormant?O->second.Grant.StateCustodian:O->second.Grant.SimOwner;
            D.NumericSourceOwnerVersion=O->second.Grant.OwnerEpoch;
        }
        Out.push_back(std::move(D));return Out.back();
    };
    std::size_t N=0;
    for (const auto& [E,P]:PlayerIntents) {if (N++==8) break;Add(E,"controlled_intent",P.Request);}
    N=0;
    for (const auto& [E,P]:Pending) {if (N++==8) break;Add(E,"request",P.Request);}
    // Surface the first blocked birth per source, rather than only arbitrary
    // event IDs behind it. This is a read-only diagnostic of the existing queue.
    N=0;for (const auto& [Source,Order]:SpawnWorkOrder)
    {
        if (Order.empty()) continue;
        const auto E=Order.begin()->second;const auto R=RetryWork.find(E);
        if (R==RetryWork.end()) continue;
        if (N++==8) break;
        Add(E,"spawn_head",R->second.Request).WaitReason=R->second.WaitReason;
    }
    N=0;for (const auto& [E,R]:RetryWork)
    {
        if (N++==8) break;
        Add(E,"plan_retry",R.Request).WaitReason=R.WaitReason;
    }
    N=0;for (const auto& [E,F]:WorkFlows)
    {
        if (N++==8) break;auto& D=Add(E,F.Decision?"commit":"prepare",F.Work.Request);
        D.Status=F.Work.Result.Status;D.Participants=F.Participants.size();D.Prepared=F.Prepared.size();D.Committed=F.Committed.size();
    }
    N=0;for (const auto& [E,R]:WaitingResults)
    {
        if (N++==8) break;WorkDiagnostic D;D.Event=E;D.Stage="result_state";D.Target=R.Target;D.Status=R.Status;D.WaitReason=LastStateImportFailure;
        for (const auto& S:R.RequiredStates) if (const auto Version=Numbers.Version({S.Object,S.Capability});Version<S.Version)
        {D.Missing={S.Object,S.Capability};D.RequiredVersion=S.Version;D.CurrentVersion=Version;break;}
        Out.push_back(std::move(D));
    }
    N=0;for (const auto& [Key,Receipt]:DeferredPeerReceipts)
    {
        if (N++==8) break;WorkDiagnostic D;D.Event=Key.second;D.Stage="result_authority";
        D.Source=Receipt.Result.StateDomain;D.Target=Receipt.Result.Target;D.RequestSender=Key.first;
        D.RequestOwnerVersion=Receipt.Header.OwnerEpoch;D.WaitReason="original domain authority and state unavailable";
        Out.push_back(std::move(D));
    }
    return Out;
}
namespace
{
Bytes Fragments(const std::vector<StateFragment>& Values)
{Writer W;W.U32(static_cast<std::uint32_t>(Values.size()));for (const auto& V:Values) WriteStateFragment(W,V);return W.Take();}
Bytes ProposalIdentity(Id Proposal) {Writer W;W.Identity(Proposal);return W.Take();}
Bytes Evidence(const OwnerWork& Work,bool Decided)
{Writer W;W.U8(Decided);W.Blob(EncodeOwnerWork(Work));return W.Take();}
Bytes EncodedEvidence(const Bytes& Work,bool Decided)
{Writer W;W.U8(Decided);W.Blob(Work);return W.Take();}
Bytes Acknowledge(Id Event,Id Proposal,bool Accepted,const std::vector<StateFragment>& Values={})
{Writer W;W.Identity(Event);W.Identity(Proposal);W.U8(Accepted?1:0);W.Blob(Fragments(Values));return W.Take();}
bool ReadAcknowledgment(std::span<const std::uint8_t> Data,Id& Event,Id& Proposal,bool& Accepted,std::vector<StateFragment>& Out)
{
    Reader R(Data);std::uint8_t Status;Bytes Body;
    if (!R.Identity(Event) || !R.Identity(Proposal) || !Proposal.Valid() || !R.U8(Status) || Status>1 || !R.Blob(Body) || !R.Done()) return false;
    Reader Parts(Body);std::uint32_t Count;if (!Parts.U32(Count) || Count>4096) return false;
    for (std::uint32_t I=0;I<Count;++I) {StateFragment V;if (!ReadStateFragment(Parts,V)) return false;Out.push_back(std::move(V));}
    if (!Parts.Done()) return false;Accepted=Status!=0;return true;
}
}
Id ClientWorld::NextSpawnToPlan(ObjectKey Source) const
{
    const auto Order=SpawnWorkOrder.find(Source);
    if (Order==SpawnWorkOrder.end()) return {};
    // Bound the number of numerically committed local flights awaiting adapters.
    // Their receipts stay at the front of the existing ordered source queue.
    constexpr std::size_t MaxPreparingFlights=8;
    std::size_t Preparing=0;
    for (const auto& [At,Event]:Order->second)
    {
        const auto Flow=WorkFlows.find(Event);
        if (Flow==WorkFlows.end() || !Flow->second.FlightBirthCommitted) return Event;
        if (++Preparing>=MaxPreparingFlights) break;
    }
    return {};
}
bool ClientWorld::WaitingForEarlierSpawn(const TransactionRequest& R) const
{
    if (R.Kind!=TransactionKind::Spawn) return false;
    const auto Order=SpawnWorkOrder.find(R.Header.Object);
    if (Order==SpawnWorkOrder.end() || Order->second.empty() || Order->second.begin()->second==R.Header.Event) return false;
    return !R.RuleId.starts_with("admit/linear/") || NextSpawnToPlan(R.Header.Object)!=R.Header.Event;
}
void ClientWorld::WakeNextSpawn(ObjectKey Source)
{
    const auto E=NextSpawnToPlan(Source);
    const auto Retry=RetryWork.find(E);
    if (Retry!=RetryWork.end() && !WaitingForEarlierSpawn(Retry->second.Request) && ReadyPeerWorkIdentities.insert(E).second)
    {ReadyPeerWork.push_back(E);RetryBatchPending=true;}
}
void ClientWorld::FinishSpawnWork(const TransactionRequest& R)
{
    NextWorkRetry=NetworkTime;
    if (R.Kind!=TransactionKind::Spawn) return;
    const auto I=SpawnWorkOrder.find(R.Header.Object);if (I==SpawnWorkOrder.end()) return;
    I->second.erase({R.StartedAt,R.Header.Event});
    if (I->second.empty()) {SpawnWorkOrder.erase(I);return;}
    const auto Head=WorkFlows.find(I->second.begin()->second);
    if (Head!=WorkFlows.end() && Head->second.FlightBirthCommitted) Head->second.RetryAt=NetworkTime;
    WakeNextSpawn(R.Header.Object);
}
bool ClientWorld::StartWork(Id Sender,const TransactionRequest& R,bool Defer)
{
    TraceScope Scope("GuLiHybrid_CoreStartWork");
    if (!Numbers.CurrentResourceRequest(R)||!ResourceMessageCurrent(R.Header)) return false;
    if (Numbers.Owner(Numbers.ExecutionDomain(R))!=Player) return false;
    if (WorkFlows.contains(R.Header.Event)) return true;
    if (R.Kind==TransactionKind::Spawn)
    {
        auto& Order=SpawnWorkOrder[R.Header.Object];Order.insert({R.StartedAt,R.Header.Event});
        if (WaitingForEarlierSpawn(R))
        {
            RetryWork[R.Header.Event]={Sender,R,"earlier_source_spawn"};return true;
        }
    }
    if (Defer)
    {
        // Retain the validated request in the existing recoverable retry set.
        // Receive bursts must not execute every transaction before a queued
        // local command or simulation input can reach the owner thread.
        auto [Entry,New]=RetryWork.try_emplace(R.Header.Event);
        Entry->second.Sender=Sender;
        Entry->second.Request=R;
        if (New)
        {
            ReadyPeerWork.push_back(R.Header.Event);ReadyPeerWorkIdentities.insert(R.Header.Event);
            RetryBatchPending=true;
        }
        return true;
    }
    // Observers consume reliable publications independently. Their receive
    // speed must not become a planning gate for this owner's resource chain.
    const auto Domain=Numbers.ExecutionDomain(R);
    if (MembershipPaused || Frozen.contains(Domain) || Numbers.Busy(Domain))
    {
        const char* Reason=MembershipPaused?"membership_pause":Frozen.contains(Domain)?"execution_domain_frozen":"execution_domain_busy";
        RetryWork[R.Header.Event]={Sender,R,Reason};return true;
    }
    OwnerWork W;std::string WaitReason;
    if (!Numbers.Plan(Sender,R,W,&WaitReason))
    {RetryWork[R.Header.Event]={Sender,R,std::move(WaitReason)};return true;}
    if (auto Entry=RetryWork.find(R.Header.Event);Entry!=RetryWork.end()) Entry->second.WaitReason.clear();
    if (W.Changes.empty())
    {
        if (R.Kind==TransactionKind::Spawn && SpawnWorkOrder.at(R.Header.Object).begin()->second!=R.Header.Event)
        {RetryWork[R.Header.Event]={Sender,R,"earlier_source_spawn"};return true;}
        if (W.Result.Status==CommitStatus::Deferred || W.Result.Status==CommitStatus::Paused) {RetryWork[R.Header.Event]={Sender,R};return true;}
        if (Sender==Player) ApplyCommit(W.Result);
        else SendMessage(Sender,MessageKind::TransactionResult,W.Event,W.Result.StateDomain,EncodeCommit(W.Result));
        FinishSpawnWork(R);
        return true;
    }
    if (ReserveApplicationResult && !ReserveApplicationResult(W))
    {RetryWork[R.Header.Event]={Sender,R,"application_output_backpressure"};return true;}
    WorkFlow Flow;Flow.Work=std::move(W);Flow.Requester=Sender;Flow.RetryAt=NetworkTime+.5;
    for (const auto& M:Flow.Work.Changes)
    {
        const auto Owner=Numbers.MutationOwner(Flow.Work,M);
        if (!Owner.Valid() || !Members.contains(Owner) || !Members.at(Owner).Online)
        {if (ReleaseApplicationResult) ReleaseApplicationResult(R.Header.Event);RetryWork[R.Header.Event]={Sender,R};return true;}
        Flow.Participants.insert(Owner);
    }
    const auto Event=Flow.Work.Event;Flow.Encoding=EncodeOwnerWork(Flow.Work);WorkFlows.emplace(Event,std::move(Flow));
    auto& Current=WorkFlows.at(Event);bool Rejected=false;
    // Reserve this planner's fragments before involving another owner. A
    // rejected local prepare must not flood remote owners with prepare/cancel
    // pairs for every hit waiting behind the same locked target.
    if (Current.Participants.contains(Player))
    {if (Numbers.Prepare(Player,Current.Work)) Current.Prepared.insert(Player);else Rejected=true;}
    if (Rejected)
    {
        Numbers.Cancel(Player,Event,Current.Work.Proposal);
        if (ReleaseApplicationResult) ReleaseApplicationResult(Event);
        WorkFlows.erase(Event);RetryWork[Event]={Sender,R,"local_prepare_rejected"};return true;
    }
    KnownWork[Event]={Current.Work,false};
    for (const auto P:Current.Participants) if (P!=Player)
        SendMessage(P,MessageKind::WorkPrepare,Event,Current.Work.Source,Current.Encoding);
    AdvanceWork(Event);return true;
}
void ClientWorld::AdvanceWork(Id Event)
{
    TraceScope Scope("GuLiHybrid_CoreAdvanceWork");
    auto I=WorkFlows.find(Event);if (I==WorkFlows.end()) return;auto& F=I->second;
    if (!F.Decision && F.Prepared==F.Participants)
    {
        F.Decision=true;KnownWork[Event]={F.Work,true};
        // A single owner's prepare/commit is one synchronous local operation.
        // Only distributed work needs a recoverable decision between commits.
        if (F.Encoding.empty()) F.Encoding=EncodeOwnerWork(F.Work);
        if (F.Participants.size()>1) Broadcast(MessageKind::WorkState,Event,F.Work.Source,EncodedEvidence(F.Encoding,true));
        const auto& Bytes=F.Encoding;
        for (const auto P:F.Participants)
        {
            if (P==Player)
            {
                if (!Numbers.Commit(Player,F.Work)) return;
                auto Published=Numbers.Published(F.Work);
                // Materialization can synchronously emit object events. Put the
                // admitted state in the ordered stream before invoking adapters.
                Broadcast(MessageKind::StateFragments,Event,F.Work.Source,Fragments(Published));
                RefreshRecords(Published);F.Committed.insert(Player);
            }
            else SendMessage(P,MessageKind::WorkCommit,Event,F.Work.Source,Bytes);
        }
    }
    if (F.Decision && F.Committed==F.Participants)
    {
        const auto& Request=F.Work.Request;
        if (Request.Kind==TransactionKind::Spawn)
        {
            const auto Order=SpawnWorkOrder.find(Request.Header.Object);
            if (Order!=SpawnWorkOrder.end() && !Order->second.empty())
            {
                const auto& Births=F.Work.Result.Births;
                if (!F.FlightBirthCommitted && F.Participants.size()==1 && F.Participants.contains(Player)
                    && Request.RuleId.starts_with("admit/linear/") && Births.size()==1 && Births.front().Grant.Object.Kind==ObjectKind::Flight)
                {
                    // The source ordinal and the new flight have already committed and been published.
                    // Prepare the next flight while this one waits for its game-thread adapter.
                    F.FlightBirthCommitted=true;
                    if (Order->second.begin()->second!=Event) ++FlightBirthsBehindHead;
                    WakeNextSpawn(Request.Header.Object);
                }
                if (Order->second.begin()->second!=Event) {F.RetryAt=NetworkTime+.01;return;}
            }
        }
        if (AwaitingApplications(F.Work.Result)) {F.RetryAt=NetworkTime+.01;return;}
        const auto Result=F.Work.Result;const auto CompletedRequest=F.Work.Request;
        WorkFlows.erase(I);RetryWork.erase(Event);KnownWork.erase(Event);
        ApplyCommit(Result);Broadcast(MessageKind::TransactionResult,Event,Result.StateDomain,EncodeCommit(Result));
        if (ReleaseApplicationResult) ReleaseApplicationResult(Event);
        FinishSpawnWork(CompletedRequest);
    }
}
bool ClientWorld::ReceiveWork(Id Sender,const Message& V)
{
    if (V.Header.Kind==MessageKind::WorkStateRequest)
    {
        Reader R(V.Body);std::uint32_t Count;
        if (!R.U32(Count) || !Count || Count>64) return false;
        std::set<StateKey> Seen;std::set<ObjectKey> Selected;
        for (std::uint32_t I=0;I<Count;++I)
        {
            StateKey Key;Revision Version;
            if (!R.Key(Key.Object) || !Key.Object.Valid() || !R.Text(Key.Capability,256) || Key.Capability.empty()
                || !R.U64(Version) || !Version || !Seen.insert(Key).second) return false;
            // A repair is a read of this peer's committed numeric state. It
            // cannot authorize a foreign object or synthesize a missing write.
            if (Numbers.Owner(Key.Object)==Player && Numbers.Version(Key)>=Version) Selected.insert(Key.Object);
        }
        if (!R.Done()) return false;
        if (Selected.empty()) return true;
        const std::vector<ObjectKey> Keys(Selected.begin(),Selected.end());
        const auto Values=Numbers.Export(Keys);
        if (Values.size()>4096) return false;
        return SendMessage(Sender,MessageKind::StateFragments,V.Header.Event,Keys.front(),Fragments(Values));
    }
    if (V.Header.Kind==MessageKind::WorkState)
    {
        Reader R(V.Body);std::uint8_t Decided;Bytes Body;OwnerWork W;
        if (!R.U8(Decided) || Decided>1 || !R.Blob(Body) || !R.Done() || !DecodeOwnerWork(Body,W) || W.Event!=V.Header.Event) return false;
        bool Participant=W.Initiator==Sender;
        for (const auto& M:W.Changes) Participant|=Numbers.MutationOwner(W,M)==Sender;
        if (!Participant || ObservedCommits.contains(W.Event)) return Participant;
        const auto Previous=KnownWork.find(W.Event);
        if (Previous!=KnownWork.end() && Previous->second.Decided && Previous->second.Work.Proposal!=W.Proposal && !W.Continuation) return false;
        KnownWork[W.Event]={std::move(W),Decided!=0};return true;
    }
    if (V.Header.Kind==MessageKind::WorkPrepare || V.Header.Kind==MessageKind::WorkCommit)
    {
        OwnerWork W;if (!DecodeOwnerWork(V.Body,W) || W.Event!=V.Header.Event || W.Initiator!=Sender) return false;
        if (W.Continuation && Numbers.Owner(Numbers.ExecutionDomain(W.Request))!=Sender) return false;
        if (V.Header.Kind==MessageKind::WorkPrepare)
        {
            bool FrozenObject=false;std::vector<ObjectKey> Owned;
            for (const auto& M:W.Changes) if (Numbers.MutationOwner(W,M)==Player)
            {FrozenObject|=Frozen.contains(M.After.Key.Object);Owned.push_back(M.After.Key.Object);}
            const bool Budget=!ReserveApplicationResult || ReserveApplicationResult(W);
            const bool Good=Budget && !FrozenObject && Numbers.Prepare(Sender,W);
            std::vector<StateFragment> Changed;
            if (!Good)
            {
                auto Current=Numbers.Export(Owned);
                for (auto& P:Current) for (const auto& M:W.Changes) if (M.After.Key==P.Key) {Changed.push_back(std::move(P));break;}
            }
            if (Good) KnownWork[W.Event]={W,W.Continuation};
            else if (Budget && ReleaseApplicationResult) ReleaseApplicationResult(W.Event);
            SendMessage(Sender,MessageKind::WorkPrepared,W.Event,W.Source,Acknowledge(W.Event,W.Proposal,Good,Changed));return true;
        }
        if (ReserveApplicationResult && !ReserveApplicationResult(W)) return false;
        const bool Good=Numbers.Commit(Sender,W);const auto Published=Good?Numbers.Published(W):std::vector<StateFragment>{};
        if (Good)
        {
            KnownWork[W.Event]={W,true};Broadcast(MessageKind::WorkState,W.Event,W.Source,Evidence(W,true));
            Broadcast(MessageKind::StateFragments,W.Event,W.Source,Fragments(Published));RefreshRecords(Published);
        }
        SendMessage(Sender,MessageKind::WorkReceipt,W.Event,W.Source,Acknowledge(W.Event,W.Proposal,Good,Published));
        if (ReleaseApplicationResult) ReleaseApplicationResult(W.Event);return true;
    }
    if (V.Header.Kind==MessageKind::WorkCancel)
    {
        Reader R(V.Body);Id Proposal;if (!R.Identity(Proposal) || !R.Done()) return false;
        Numbers.Cancel(Sender,V.Header.Event,Proposal);
        const auto K=KnownWork.find(V.Header.Event);
        if (K!=KnownWork.end() && K->second.Work.Initiator==Sender && K->second.Work.Proposal==Proposal && !K->second.Decided)
        {KnownWork.erase(K);if (ReleaseApplicationResult) ReleaseApplicationResult(V.Header.Event);}
        return true;
    }
    if (V.Header.Kind==MessageKind::WorkPrepared || V.Header.Kind==MessageKind::WorkReceipt)
    {
        Id Event,Proposal;bool Accepted;std::vector<StateFragment> Values;
        if (!ReadAcknowledgment(V.Body,Event,Proposal,Accepted,Values) || Event!=V.Header.Event) return false;
        auto I=WorkFlows.find(Event);if (I==WorkFlows.end()) return true;
        if (I->second.Work.Proposal!=Proposal) return true;
        if (!I->second.Participants.contains(Sender)) return false;
        if (V.Header.Kind==MessageKind::WorkPrepared)
        {
            if (I->second.Decision) return true;
            if (!Accepted)
            {
                const auto W=I->second.Work;const auto Requester=I->second.Requester;
                for (const auto P:I->second.Participants)
                {if (P==Player) Numbers.Cancel(Player,Event,W.Proposal);else SendMessage(P,MessageKind::WorkCancel,Event,W.Source,ProposalIdentity(W.Proposal));}
                WorkFlows.erase(I);
                if (ReleaseApplicationResult) ReleaseApplicationResult(Event);
                if (!Values.empty() && Numbers.Import(Sender,Values)) RefreshRecords(Values);
                RetryWork[Event]={Requester,W.Request};NextWorkRetry=NetworkTime;return true;
            }
            I->second.Prepared.insert(Sender);
        }
        else
        {
            if (!I->second.Decision || !Accepted) return false;
            // This planner already validated the exact decided birth. A shared
            // group's owner need not own its parent. Admit only these proposal
            // grants; unrelated unknown objects still require room admission.
            std::map<ObjectKey,Authority> BirthGrants;
            for (const auto& B:I->second.Work.Result.Births)
                for (const auto& M:I->second.Work.Changes) if (M.After.Key.Object==B.Grant.Object && M.After.Key.Capability=="object")
                {
                    Reader R(M.After.Value);ObjectRecord O;
                    if (!ReadObject(R,O) || !R.Done() || O.Grant.Object!=B.Grant.Object) return false;
                    BirthGrants.emplace(B.Grant.Object,O.Grant);
                }
            if (!Numbers.Import(Sender,Values,false,&BirthGrants)) return false;
            RefreshRecords(Values);I->second.Committed.insert(Sender);
        }
        AdvanceWork(Event);return true;
    }
    return false;
}
namespace
{
class RetrySlice
{
public:
    explicit RetrySlice(double Seconds):Budget(Seconds),Started(std::chrono::steady_clock::now()) {}
    bool CanVisit(std::size_t Visited) const
    {
        return !Visited || !(Budget>0) || std::chrono::duration<double>(std::chrono::steady_clock::now()-Started).count()<Budget;
    }
private:
    double Budget;
    std::chrono::steady_clock::time_point Started;
};
template<class B,class F>
bool VisitRetryBatch(std::deque<Id>& Events,std::size_t Limit,double Seconds,B&& BuildRound,F&& Visit)
{
    // Keep one frozen round across owner turns. Rebuilding and checking the
    // entire pending map before each four-item slice made backlog maintenance
    // quadratic and starved the ordered UE application acknowledgments.
    bool Refilled=false;
    const auto Refill=[&]{if (Events.empty() && !Refilled) {BuildRound();Refilled=true;}};
    Refill();const auto Count=Limit?Limit:Events.size();
    RetrySlice Slice(Seconds);
    for (std::size_t N=0;N<Count && Slice.CanVisit(N);++N)
    {
        Refill();if (Events.empty()) break;
        const auto Event=Events.front();Events.pop_front();Visit(Event);
    }
    return !Events.empty();
}
}
void ClientWorld::PollNetwork(double Now,std::size_t RetryBatchLimit,double RetryPhaseSeconds)
{
    RetryBatchPending=false;
    if (!std::isfinite(Now) || Now<NetworkTime || !Failure.empty()) return;NetworkTime=Now;
    PollResourceSnapshots();
    for (auto& [Key,Retry]:PreparingApplications) if (Retry<=Now)
    {Retry=Now+.1;if (const auto A=Adapters.find(Key);A!=Adapters.end()) A->second->RetryPreparation();}
    FlushPublications();
    RetryPeerStates();
    RetryPeerReceipts();
    FlushCommandOutbox();
    RetryBatchPending|=VisitRetryBatch(IntentRetryRound,RetryBatchLimit,RetryPhaseSeconds,
        [&]{for (const auto& [E,I]:PlayerIntents) if (I.RetryAt<=Now) IntentRetryRound.push_back(E);},[&](Id E)
    {
        TraceScope Phase("GuLiHybrid_MaintenanceIntent");
        const auto Found=PlayerIntents.find(E);if (Found==PlayerIntents.end()) return;auto& I=Found->second;
        if (I.RetryAt>Now || !HasControl(I.Request.Header.Object)) return;
        I.RetryAt=Now+.5;const auto K=I.Request.Header.Object;
        if (HasSimulation(K)) {if (I.Admit) SubmitAdmitted(I.Request);else Submit(I.Request,{});}
        else
        {Writer W;W.U8(I.Admit?1:0);W.Blob(EncodeTransaction(I.Request));SendMessage(Numbers.Owner(K),MessageKind::TransactionIntent,E,K,W.Take());}
    });
    for (auto I=EarlyHandoffStates.begin();I!=EarlyHandoffStates.end();) if (Now-I->second.ReceivedAt>10) I=EarlyHandoffStates.erase(I);else ++I;
    std::vector<Revision> ReadyImports;
    for (const auto& [ID,Entry]:EarlyHandoffStates)
    {
        // This retained cut is immutable. A pending GT request cannot change
        // until an ordered reply or cancellation arrives on the owner thread.
        // New network packets still take the full validation path immediately.
        if (!Entry.WaitingApplications.empty() && ApplicationProgressRevision
            && std::all_of(Entry.WaitingApplications.begin(),Entry.WaitingApplications.end(),
                [&](const auto& P){return P.second==ApplicationProgressRevision(P.first);})) continue;
        if (std::all_of(Entry.Cut->State.Objects.begin(),Entry.Cut->State.Objects.end(),[&](const auto& P)
            {return Transfers.contains(P.Record.Grant.Object);}) && !Entry.Cut->State.Objects.empty()
            && Transfers.at(Entry.Cut->State.Objects.front().Record.Grant.Object).IdValue==ID) ReadyImports.push_back(ID);
    }
    for (const auto ID:ReadyImports)
    {
        auto Entry=std::move(EarlyHandoffStates.at(ID));EarlyHandoffStates.erase(ID);
        const auto Source=Entry.Cut->State.Source;InstallHandoffCut(Source,std::move(Entry.Cut));
        if (auto I=EarlyHandoffStates.find(ID);I!=EarlyHandoffStates.end()) I->second.ReceivedAt=Entry.ReceivedAt;
    }
    DrainCommands();
    // Network retries and acknowledgments continue during membership pauses.
    // They do not depend on any simulator's logical age.
    // Both the exporting and importing side retain pending work while frozen.
    // Neither may send it past the captured boundary before ownership commits.
    RetryBatchPending|=VisitRetryBatch(PendingRetryRound,RetryBatchLimit,RetryPhaseSeconds,
        [&]{for (const auto& [E,P]:Pending) if (P.RetryAt<=Now) PendingRetryRound.push_back(E);},[&](Id E)
    {
        TraceScope Phase("GuLiHybrid_MaintenancePending");
        const auto I=Pending.find(E);if (I==Pending.end()) return;auto& P=I->second;
        if (P.RetryAt>Now || Frozen.contains(P.Request.Header.Object)) return;
        P.RetryAt=Now+.5;
        const auto Domain=Numbers.ExecutionDomain(P.Request);const auto Peer=Numbers.Owner(Domain);
        if (!Peer.Valid()) return;
        if (Peer==Player)
        {
            const auto Retry=RetryWork.find(E);
            if (Retry==RetryWork.end() || !WaitingForEarlierSpawn(Retry->second.Request)) StartWork(Player,P.Request);
        }
        else Transmit(Peer,{P.Request.Header,EncodeTransaction(P.Request)});
    });
    if (Now>=NextWorkRetry || !WorkRetryRound.empty())
    {
        TraceScope Scope("GuLiHybrid_CoreRetryWork");
        const bool NewRound=WorkRetryRound.empty();
        if (NewRound) NextWorkRetry=Now+.1;
        {
            // Freeze identities once per retry round. Failed starts can requeue
            // themselves, but cannot monopolize later slices of this round.
            if (NewRound) for (const auto& [E,R]:RetryWork)
                if (!ReadyPeerWorkIdentities.contains(E) && !WaitingForEarlierSpawn(R.Request)) WorkRetryRound.push_back(E);
            if (NewRound) std::stable_sort(WorkRetryRound.begin(),WorkRetryRound.end(),[&](Id A,Id B)
                {return RetryWork.at(A).Request.StartedAt<RetryWork.at(B).Request.StartedAt;});
            const auto Count=RetryBatchLimit?RetryBatchLimit:WorkRetryRound.size();
            RetrySlice Slice(RetryPhaseSeconds);
            for (std::size_t N=0;N<Count && !WorkRetryRound.empty() && Slice.CanVisit(N);++N)
            {
                const auto E=WorkRetryRound.front();WorkRetryRound.pop_front();
                const auto I=RetryWork.find(E);if (I==RetryWork.end()) continue;
                auto Request=std::move(I->second);RetryWork.erase(I);
                if (!WorkFlows.contains(E)) StartWork(Request.Sender,Request.Request);
            }
        }
        RetryBatchPending|=!WorkRetryRound.empty();
        if (NewRound) for (auto& [E,K]:KnownWork)
        {
            if (Members.contains(K.Work.Initiator) && Members.at(K.Work.Initiator).Online) continue;
            if (!K.Decided) {Numbers.Cancel(K.Work.Initiator,E,K.Work.Proposal);continue;}
            if (Numbers.Owner(Numbers.ExecutionDomain(K.Work.Request))!=Player || WorkFlows.contains(E)) continue;
            auto W=K.Work;if (!Numbers.Resume(W)) continue;
            if (ReserveApplicationResult && !ReserveApplicationResult(W)) continue;
            WorkFlow F;F.Work=W;F.Requester=Player;F.RetryAt=Now;
            for (const auto& M:W.Changes) {const Id Owner=Numbers.MutationOwner(W,M);if (Owner.Valid()) F.Participants.insert(Owner);}
            if (F.Participants.empty()) continue;
            if (F.Participants.contains(Player) && Numbers.Prepare(Player,W)) F.Prepared.insert(Player);
            WorkFlows.emplace(E,std::move(F));K.Work=std::move(W);
        }
    }
    // Newly received facts get a bounded first attempt without the failed-work
    // retry delay. Their FIFO and the frozen retry round are independent, so
    // continuous arrivals cannot starve previously blocked transactions.
    const auto PeerCount=RetryBatchLimit?RetryBatchLimit:ReadyPeerWork.size();
    RetrySlice PeerSlice(RetryPhaseSeconds);
    for (std::size_t N=0;N<PeerCount && !ReadyPeerWork.empty() && PeerSlice.CanVisit(N);++N)
    {
        TraceScope Phase("GuLiHybrid_MaintenancePeer");
        const auto E=ReadyPeerWork.front();ReadyPeerWork.pop_front();ReadyPeerWorkIdentities.erase(E);
        const auto I=RetryWork.find(E);if (I==RetryWork.end()) continue;
        auto Request=std::move(I->second);RetryWork.erase(I);
        if (!WorkFlows.contains(E)) StartWork(Request.Sender,Request.Request);
    }
    RetryBatchPending|=!ReadyPeerWork.empty();
    RetryBatchPending|=VisitRetryBatch(WorkFlowRetryRound,RetryBatchLimit,RetryPhaseSeconds,
        [&]{for (const auto& [E,F]:WorkFlows) if (F.RetryAt<=Now) WorkFlowRetryRound.push_back(E);},[&](Id E)
    {
        TraceScope Phase("GuLiHybrid_MaintenanceWorkFlow");
        auto I=WorkFlows.find(E);if (I==WorkFlows.end()) return;auto& F=I->second;
        if (F.RetryAt>Now) return;
        F.RetryAt=Now+.5;
        std::set<Id> CurrentOwners;bool OwnersReady=true;
        for (const auto& M:F.Work.Changes)
        {const Id Owner=Numbers.MutationOwner(F.Work,M);OwnersReady&=Owner.Valid() && Members.contains(Owner) && Members.at(Owner).Online;CurrentOwners.insert(Owner);}
        if (!OwnersReady) return;
        if (CurrentOwners!=F.Participants)
        {
            const auto Old=F.Work;
            for (const auto P:F.Participants)
            {if (P==Player) Numbers.Cancel(Player,E,Old.Proposal);else SendMessage(P,MessageKind::WorkCancel,E,Old.Source,ProposalIdentity(Old.Proposal));}
            if (!F.Decision)
            {const auto Requester=F.Requester;WorkFlows.erase(I);if (ReleaseApplicationResult) ReleaseApplicationResult(E);RetryWork[E]={Requester,Old.Request};return;}
            if (!Numbers.Resume(F.Work)) return;
            F.Encoding.clear();
            if (ReserveApplicationResult && !ReserveApplicationResult(F.Work)) return;
            F.Participants=std::move(CurrentOwners);F.Prepared.clear();F.Committed.clear();F.Decision=false;KnownWork[E]={F.Work,true};
        }
        if (F.Encoding.empty()) F.Encoding=EncodeOwnerWork(F.Work);
        const auto& Body=F.Encoding;
        for (const auto Peer:F.Participants)
        {
            if (Peer==Player)
            {
                if (!F.Decision && !F.Prepared.contains(Peer) && Numbers.Prepare(Player,F.Work)) F.Prepared.insert(Peer);
                if (F.Decision && !F.Committed.contains(Peer) && Numbers.Commit(Player,F.Work))
                {const auto Published=Numbers.Published(F.Work);Broadcast(MessageKind::StateFragments,E,F.Work.Source,Fragments(Published));RefreshRecords(Published);F.Committed.insert(Peer);}
            }
            else if (!F.Decision && !F.Prepared.contains(Peer)) SendMessage(Peer,MessageKind::WorkPrepare,E,F.Work.Source,Body);
            else if (F.Decision && !F.Committed.contains(Peer)) SendMessage(Peer,MessageKind::WorkCommit,E,F.Work.Source,Body);
        }
        AdvanceWork(E);
    });
    // Keep blocked results in place. Rebuilding this entire map on every poll
    // repeatedly copies birth records and capability payloads during combat.
    // Freeze identities once per round; dependency checks belong inside the
    // bounded slice, and final completion still goes through ApplyCommit.
    RetryBatchPending|=VisitRetryBatch(WaitingResultRound,RetryBatchLimit,RetryPhaseSeconds,
        [&]{for (const auto& [E,R]:WaitingResults) WaitingResultRound.push_back(E);},[&](Id E)
    {
        TraceScope Phase("GuLiHybrid_MaintenanceReadyResult");
        const auto I=WaitingResults.find(E);if (I==WaitingResults.end()) return;
        if (!CommitDependenciesReady(I->second)) return;
        auto Result=std::move(I->second);WaitingResults.erase(I);ApplyCommit(Result);
    });
    if (Now>=NextStateRepair)
    {
        TraceScope Scope("GuLiHybrid_CoreStateRepair");
        NextStateRepair=Now+1.;
        std::map<Id,std::map<StateKey,Revision>> Missing;
        // A birth body can expire from the bounded defer queue before its
        // control-plane grant arrives. Repair that authenticated live grant
        // even when no local requester is waiting for the original result.
        for (const auto& [K,Grant]:PendingGrants)
        {
            if (Grant.State!=Life::Alive || Directory.contains(K)) continue;
            const Id Owner=Grant.Dormant?Grant.StateCustodian:Grant.SimOwner;
            if (!Owner.Valid() || Owner==Player || !Members.contains(Owner) || !Members.at(Owner).Online) continue;
            auto& Requests=Missing[Owner];
            if (Requests.size()<64) Requests.emplace(StateKey{K,"object"},1);
        }
        const auto Collect=[&](const CommitResult& R)
        {
            for (const auto& Required:R.RequiredStates)
            {
                const StateKey Key{Required.Object,Required.Capability};
                if (Numbers.Version(Key)>=Required.Version) continue;
                Id Owner=Numbers.Owner(Key.Object);
                if (!Owner.Valid())
                    if (const auto Grant=PendingGrants.find(Key.Object);Grant!=PendingGrants.end())
                        Owner=Grant->second.Dormant?Grant->second.StateCustodian:Grant->second.SimOwner;
                const auto Use=[&](const ObjectRecord& O)
                {if (!Owner.Valid() && O.Grant.Object==Key.Object) Owner=O.Grant.Dormant?O.Grant.StateCustodian:O.Grant.SimOwner;};
                for (const auto& O:R.Objects) Use(O);
                for (const auto& O:R.Births) Use(O);
                if (R.FinalizedWork) Use(*R.FinalizedWork);
                if (!Owner.Valid() || Owner==Player || !Members.contains(Owner) || !Members.at(Owner).Online) continue;
                auto& Requests=Missing[Owner];
                if (Requests.size()<64 || Requests.contains(Key)) Requests[Key]=std::max(Requests[Key],Required.Version);
            }
        };
        for (const auto& [Event,R]:WaitingResults) Collect(R);
        for (const auto& [Key,Receipt]:DeferredPeerReceipts)
        {
            Collect(Receipt.Result);
            // Querying a body conveys no write authority. Its normal import
            // still needs the original parent or exact room birth grant.
            auto& Requests=Missing[Key.first];const StateKey Domain{Receipt.Result.StateDomain,"object"};
            if (Requests.size()<64 || Requests.contains(Domain)) Requests[Domain]=std::max<Revision>(Requests[Domain],1);
        }
        for (const auto& [Event,K]:KnownWork) if (K.Decided) Collect(K.Work.Result);
        for (const auto& [Peer,Requests]:Missing)
        {
            Writer W;W.U32(static_cast<std::uint32_t>(Requests.size()));
            for (const auto& [Key,Version]:Requests) {W.Key(Key.Object);W.Text(Key.Capability);W.U64(Version);}
            SendMessage(Peer,MessageKind::WorkStateRequest,{},Requests.begin()->first.Object,W.Take());
        }
    }
    std::vector<ObjectHandoff> WaitingTransfers;
    for (const auto K:FreezeRequested) if (Transfers.contains(K)) WaitingTransfers.push_back(Transfers.at(K));
    std::set<std::tuple<Id,Id,Id>> BlockedGroups;
    for (const auto& T:WaitingTransfers)
    {
        // A successful cut removes all its members. A pending cut has already
        // inspected this group's next ordered batch: retrying once per member
        // cannot advance its application barrier during this same owner turn.
        if (!FreezeRequested.contains(T.Object)) continue;
        const auto Group=std::tuple{T.Group,T.Source,T.Target};
        if (T.Group.Valid() && BlockedGroups.contains(Group)) continue;
        const auto Before=FreezeRequested.size();
        FreezeHandoff(T);
        if (T.Group.Valid() && FreezeRequested.size()>=Before) BlockedGroups.insert(Group);
    }
}
}
