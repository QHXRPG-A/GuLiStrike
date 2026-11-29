#pragma once

#include "CoreMinimal.h"

class UDataTable;

namespace GuLiXuntianAirGun
{
    enum class EType : uint8 { None, CIWS, SingleBarrel };

    inline const FName CIWSPart(TEXT("SC_CIWS"));
    inline const FName SingleBarrelPart(TEXT("SC_Single_Barrel_Turret"));
    // Existing CIWS flights keep their original damage-rule identity.
    inline const FName CIWSSlot(TEXT("Xuntian.AirGuns"));
    inline const FName SingleBarrelSlot(TEXT("Xuntian.SingleBarrel"));

    inline EType FromSlot(FName Slot)
    {
        if (Slot == CIWSSlot) return EType::CIWS;
        if (Slot == SingleBarrelSlot) return EType::SingleBarrel;
        return EType::None;
    }

    inline FName ToSlot(EType Type)
    {
        if (Type == EType::CIWS) return CIWSSlot;
        if (Type == EType::SingleBarrel) return SingleBarrelSlot;
        return NAME_None;
    }

    struct FProfile
    {
        FName Slot;
        float Damage = 0;
        double Interval = 0;
        FVector2f BurstSeconds = FVector2f::ZeroVector;
        FVector2f FirstDelaySeconds = FVector2f::ZeroVector;
        FVector2f TracerScale = FVector2f::UnitVector; // Length and core width relative to the wingman round.
        bool Read(const UDataTable* Parts, FName PartId);
    };
}
