# 当前工作

> 自动生成，请勿手改。运行 `progress_docs.py build` 刷新。

## 待确认需求

| 工作项 | 模块 | 任务 | 下一步 | 更新 |
|---|---|---|---|---|
| [基地建造玩法探索草案 v0.1](../RequirementDocument/20260831-基地建造玩法探索.md) | assets, building, combat, commander, ship | — | 玩家能说明选址和建筑选择的原因、放弃的其他投入，以及队友的作用 | 2026-09-17 |
| [GuLiStrike：5v5 大战场玩法策划草案](../RequirementDocument/20260826-5v5大战场玩法草案.md) | building, commander, network, ship, wingman | — | 按首版 3v3 需求细化 Ship 战略机动与三线选牌节奏，验证操作者如何制造可被指挥官兑现的突破。 | 2026-09-17 |
| [指挥官兵种技能、Ship 武器通道与 Roguelike 升级归属 — 技术方案](../DevelopmentDocumentation/20260905-指挥官兵种技能与Roguelike升级归属.md) | commander, network, ship, ui, wingman | 9/18 (50%) | P1：稳定绑定、可扩展通道定义、兼容校验、启用/移除与完整 Loadout 版本；代码已覆盖 Army/Wingman，仍待 P3 协议定向验证 | 2026-09-07 |
| [非 Mass 大规模弹道与特效架构 — 技术方案](../DevelopmentDocumentation/20260906-非Mass大规模弹道与特效架构.md) | combat, commander, network, vfx, wingman | 0/17 (0%) | 用户确认范围假设：仅特效/弹道栈不用 Mass，不移除单位系统 Mass | 2026-09-06 |
| [据点混凝土巨构模型 — 技术方案](../DevelopmentDocumentation/20260905-据点混凝土巨构模型.md) | assets, building, combat, commander, vfx | 9/9 (100%) | — | 2026-09-05 |

## 规划中

| 工作项 | 模块 | 任务 | 下一步 | 更新 |
|---|---|---|---|---|
| [六座 SSF 建筑工业标识配色参考 A](../RequirementDocument/20261112-SSF建筑工业标识配色参考A.md) | art, assets, rendering | — | — | 2026-11-13 |
| [实时势力范围与阵营覆盖](../RequirementDocument/20260916-实时势力范围与阵营覆盖.md) | building, commander, map, ui | — | 围绕现有据点与Territory梳理势力源、扩散规则、刷新方式及覆盖渲染，形成技术方案。 | 2026-09-16 |
| [首版 Demo 3v3、Ship 战略机动与高频选牌](../RequirementDocument/20260909-Demo3v3与Ship战略机动及高频选牌.md) | combat, commander, economy, ship, ui | — | 细化战略机动的调用与支付方式、出入口和僚机随行规则，以及三线选牌频率、单次强化幅度和 Ship 卡牌内容规划。 | 2026-09-09 |
| [蓝矿、红矿、据点维护与三线 Roguelike 成长](../RequirementDocument/20260908-蓝矿红矿与据点维护及三线Roguelike成长.md) | building, combat, commander, economy, ship | — | 细化维护及断供恢复、战略机动支付与采集加工参数，以及三线经验曲线、Ship 高频选牌和强力牌费用。 | 2026-09-09 |

## 实施中

| 工作项 | 模块 | 任务 | 下一步 | 更新 |
|---|---|---|---|---|
| [游骑兵主线程整帧平均降低30%](../DevelopmentDocumentation/20261106-游骑兵主线程整帧降低30.md) | network, performance, rendering, ui | 2/7 (29%) | 编译第三批优化并在同负载三轮复测，继续推进至完整主线程平均降低30%。 | 2026-11-06 |
| [近期性能优化 — 开发汇总（10月18–21日）](../DevelopmentDocumentation/20261021-近期性能优化.md) | combat, commander, navigation, network, performance, presentation, tools, ui | 2/6 (33%) | 减少回执匹配、前置快照与起步提交成本；候选维持各自默认状态，全部成员响应稳定达标后再复核整帧性能，玩家效果独立验收。 | 2026-10-21 |
| [DIY 飞船（模块化装配 + 飞行中热切换） — 技术方案](../DevelopmentDocumentation/20260820-DIY飞船.md) | assets, network, ship, ui | 25/26 (96%) | 用户手动加 7 个 socket（教程见下，坐标已定稿） | 2026-10-10 |
| [地面机枪飞行弹丸与僚机弹效复用](../DevelopmentDocumentation/20260917-游骑兵弹幕肉鸽与塔防建造.md) | building, combat, network, vfx | 6/6 (100%) | 跟踪既有导弹夹具和挂点断言失配；地面弹丸、配色与5Hz专项留待后续安排。 | 2026-09-21 |
| [游戏内 GM 分页浮层面板 — 技术方案](../DevelopmentDocumentation/20260910-游戏内GM分页浮层面板.md) | combat, commander, network, ui | 5/6 (83%) | 重启源码版 Editor，完成三分辨率、Commander/Ground/Air、Standalone/Listen/客户端的人工 PIE 验收。 | 2026-09-10 |
| [地图战略点标注与数据导出工具 — 技术方案](../DevelopmentDocumentation/20260906-地图战略点标注与数据导出工具.md) | assets, building, commander, data-pipeline, map-authoring | 15/22 (68%) | M2 完整验收（实现完成，交互矩阵待验收） | 2026-09-07 |

## 阻塞中

暂无。

## 待验收

| 工作项 | 模块 | 任务 | 下一步 | 更新 |
|---|---|---|---|---|
| [游骑兵世界UI分档与敌方变化提示 — 实施与验收](../DevelopmentDocumentation/20261106-游骑兵世界UI分档与敌方变化提示.md) | combat, performance, ui | — | 在 GroundSceneUIFeedback_Entry 核验描边距离分档、阵营判定和同批次实例隔离。 | 2026-11-25 |
| [固定阵营分工与简化接管 — 技术方案](../DevelopmentDocumentation/20261115-固定阵营分工与简化接管.md) | commander, network, resources | 7/7 (100%) | 在现有地图验证正常PIE输入、接管后的F1/F2/F3操作与玩家效果；EOS和跨机器联机另行验收。 | 2026-11-16 |
| [2v2指挥官与无双席位 — 双载具构建交付](../DevelopmentDocumentation/20261114-2v2指挥官与无双席位.md) | commander, network, ui | 10/11 (91%) | 玩家验证空地切换、未操控单位及召唤物模拟。 | 2026-11-14 |
| [游骑兵交战长帧治理](../DevelopmentDocumentation/20261106-游骑兵交战长帧治理.md) | network, performance, rendering, ui | 8/9 (89%) | 用户在LVL_CommanderMassPrototype的PerfGroundCombatHitches_Entry核验游骑兵操作、HUD和首次命中特效；原始渲染尖峰再次发生时用新增资源名称计时追踪。 | 2026-11-06 |
| [Hybrid状态应用耗时优化 — 技术方案](../DevelopmentDocumentation/20261106-Hybrid状态应用耗时优化.md) | network, performance | 7/7 (100%) | 用户在LVL_CommanderMassPrototype蓝方前沿交战区核验弹道、瞄准、命中、伤害、采矿和生产表现；入口PerfHybridCPU_Entry。 | 2026-11-06 |
| [非Mass飞行弹丸六项性能优化 — 分析与开发方案](../DevelopmentDocumentation/20261009-非Mass飞行弹丸六项性能优化.md) | combat, network, performance, presentation, vfx | 12/13 (92%) | 玩家在对应地图核对开火、命中与弹道表现。跨版本混连、晚加入和所有权交接可单独验证。 | 2026-11-06 |
| [游骑兵与Mass子弹弹道照明优化](../DevelopmentDocumentation/20261028-游骑兵与Mass子弹弹道照明优化.md) | performance, vfx | 5/6 (83%) | 玩家在CommanderMassPrototype选择Commander，确认弹丸和尾迹不再发黑、友黄敌红及命中后消散；照明和同负载性能仍待验收。 | 2026-11-02 |
| [据点巨物尺寸与轻微浮动 — 技术方案与交付](../DevelopmentDocumentation/20261028-据点巨物尺寸与轻微浮动.md) | assets, building, commander | — | 玩家从指挥官入口验收最新光柱强度、白腰带、三色、自转与浮空；换主及运输验收边界保持。 | 2026-10-29 |
| [重防号Q水平射程](../DevelopmentDocumentation/20261028-重防号Q水平射程.md) | combat, commander | 4/5 (80%) | 玩家在原型图以239米和241米标记验收水平边界及拒绝后不扣冷却。 | 2026-10-28 |
| [肉鸽卡牌美术资源数据管线 — 实施与交付](../DevelopmentDocumentation/20261027-肉鸽卡牌美术资源数据管线.md) | assets, ui | 9/9 (100%) | 用户在LVL_CardArtworkCatalogReview进入PIE浏览当前折射子弹，按ArtworkId切换其他牌面核验效果。 | 2026-10-27 |
| [GroundMech功能目录与职责整理 — 实施记录](../DevelopmentDocumentation/20261027-GroundMech功能目录与职责整理.md) | combat, input, network | 7/8 (88%) | 在LVL_CommanderMassPrototype选择Ground，玩家回归移动/瞄准/开火/喷气/闪现和控制恢复；本轮未运行PIE或读图测试。 | 2026-10-27 |
| [游骑兵闪现GAS与绿色能量拖尾 — 技术方案](../DevelopmentDocumentation/20261027-游骑兵闪现GAS与绿色能量拖尾.md) | combat, input, network, vfx | 13/15 (87%) | 在LVL_CommanderMassPrototype选择Ground按Shift，玩家核验左侧/下沿铺屏、机甲形体与镜头恢复；联机与中断全组合另行验收。 | 2026-10-27 |
| [重防号待机悬浮调整 — 实施与交付](../DevelopmentDocumentation/20261026-重防号待机悬浮调整.md) | commander, presentation | 5/6 (83%) | 玩家观察至少11秒待机，再核验启停、离屏返回和挂点跟随效果。 | 2026-10-26 |
| [开局席位选择UI — 实施与交付](../DevelopmentDocumentation/20261026-开局席位选择UI.md) | network, ui | 7/7 (100%) | 玩家在LVL_CommanderMassPrototype点击播放，依次核验三个席位及取消/重开。 | 2026-10-26 |
| [地面与低空移动层隔离 — 实施与交付](../DevelopmentDocumentation/20261026-地面与低空移动层隔离.md) | commander, network | 8/8 (100%) | 玩家在LVL_CommanderMassPrototype的Review/GroundLowAir场地核验跨层互通、同层交互及重防号30米高度。 | 2026-10-26 |
| [GuLi 独立地图设计器 — 技术方案与交付](../DevelopmentDocumentation/20261024-GuLi独立地图设计器.md) | map, map-authoring, navigation, resources | 9/10 (90%) | 用户通过 Tools/MapDesigner/start.cmd 验收交互和视觉，完成设计后将导出目录交给助手应用 UE。 | 2026-10-25 |
| [Mass避障简化与转向提速 — 技术方案](../DevelopmentDocumentation/20261011-Mass避障简化与转向提速.md) | commander, navigation, performance, presentation | 9/10 (90%) | 玩家通过原地图固定优化入口核对窄路、墙边、拥堵和重防号转向观感；网络协议整改另立任务。 | 2026-10-11 |
| [PIE性能基线与快照多线程优化 — 技术方案](../DevelopmentDocumentation/20261010-PIE性能基线与快照多线程优化.md) | combat, performance, presentation, ui | 10/11 (91%) | 玩家按原地图网络诊断入口验收保留功能；本轮四候选停止推进，不自动继续P95实验。初始化StateTree异常与压力网络积压另列待确认。 | 2026-10-11 |
| [工程车地面动态避障 — 技术方案](../DevelopmentDocumentation/20260915-工程车地面动态避障.md) | commander, navigation, resources | 4/4 (100%) | 本轮容量调整已编译；重新开启独立服务端PIE，核对自动增援后的Crowd容量及工程车避让。 | 2026-10-11 |
| [客户端表现管线技能与枪口批量化 — 技术方案](../DevelopmentDocumentation/20261010-客户端表现管线技能与枪口批量化.md) | combat, performance, presentation, vfx | 8/9 (89%) | 玩家打开LVL_CommanderMassPrototype验收枪口外观与实战行为；压力枪口收益需上游可靠事件积压解除后复测，不在本轮改动网络。 | 2026-10-10 |
| [命中特效事件批量承载与生命周期优化 — 技术方案](../DevelopmentDocumentation/20261009-命中特效事件批量承载与生命周期优化.md) | combat, performance, presentation, vfx | 11/12 (92%) | 玩家直接打开LVL_CommanderMassPrototype的PIE验收视觉及玩法效果；FPS对照暂缓。 | 2026-10-10 |
| [僚机对地导弹共用表现与脉冲预警优化 — 技术方案](../DevelopmentDocumentation/20261009-僚机对地导弹共用表现与脉冲预警优化.md) | combat, data-pipeline, network, performance, presentation, vfx, wingman | 16/19 (84%) | 玩家直接打开LVL_CommanderMassPrototype的PIE验收视觉及玩法效果；FPS对照暂缓。 | 2026-10-10 |
| [客户端视野裁剪与特效三档LOD优化 — 技术方案](../DevelopmentDocumentation/20261009-客户端视野裁剪与特效三档LOD优化.md) | combat, commander, performance, presentation, ui, vfx | 14/16 (88%) | 玩家直接打开LVL_CommanderMassPrototype的PIE验收视觉及玩法效果；FPS对照暂缓。 | 2026-10-10 |
| [游戏左上角帧率与延迟显示](../DevelopmentDocumentation/20260923-游戏左上角帧率与延迟显示.md) | commander, performance, ui | 8/11 (73%) | 用户自行打开编辑器，在LVL_CommanderMassPrototype的NetworkHUD_Entry按原流程验证指标。 | 2026-10-10 |
| [PIE游戏线程耗时与避障候选查询优化 — 技术方案](../DevelopmentDocumentation/20261009-PIE游戏线程耗时与避障候选查询优化.md) | combat, commander, navigation, performance, ui | 8/9 (89%) | 保留避障交叉/停止/改令/环境边缘的玩家反馈；查询已达预算，追加性能优先按截帧报告处理命中特效和Ship生命周期。 | 2026-10-09 |
| [场景UI来源注册与绘制缓存优化 — 技术方案](../DevelopmentDocumentation/20261009-场景UI来源注册与绘制缓存优化.md) | building, commander, performance, ship, ui | 10/11 (91%) | 保留四叶缓存后裁剪/建造预览/HUD期限/Ship面板的玩家反馈；区分场景UI与全局Slate成本，性能按截帧热点继续推进。 | 2026-10-09 |
| [采矿激光与机枪闪光性能优化 — 技术方案](../DevelopmentDocumentation/20261009-采矿激光与机枪闪光性能优化.md) | building, combat, commander, performance, resources, vfx | 11/12 (92%) | 按截帧证据给命中特效补真正新建/复用/完成计数，比较空闲池与稳定槽位批次；新组合继续正式使用，保留细节玩家反馈。 | 2026-10-09 |
| [统一模型目录与本地阵营改色 — 源码与场景交付](../DevelopmentDocumentation/20261008-统一模型目录与本地阵营改色.md) | assets, commander, data, ground_mech, rendering, ship, ui | — | 用户在Mass地图或新版UE画廊确认扫荡者最终观感；保留其他已核对证据和未验证的长期稳定、飞船运行边界。 | 2026-10-09 |
| [十四模型仅配色 Blender 成品 B_v1 — 实际成品审核](../DevelopmentDocumentation/20261008-十四模型仅配色Blender成品B_v1.md) | art, assets, rendering | 5/7 (71%) | 用户在当前UE画廊确认最终观感；已放行的本B版本不重复请求导入许可。 | 2026-10-09 |
| [场景UI环境隔离与本地阵营配色 — 源码与模型对照交付](../DevelopmentDocumentation/20261008-场景UI环境隔离与本地阵营配色.md) | art, assets, building, commander, rendering, ui | 6/9 (67%) | 用户在Mass地图确认全部场景UI操作与最终观感；未覆盖功能和长期性能仍按当前模型目录记录。 | 2026-10-09 |
| [Mass单位脚环统一20cm — 实施记录](../DevelopmentDocumentation/20261007-Mass单位脚环统一20cm.md) | commander, ui | 4/5 (80%) | 玩家在Mass地图确认当前Slate脚环的20cm宽度、同色选择标记和环境表现。 | 2026-10-09 |
| [彼之矛工程车建造与四足重炮](../DevelopmentDocumentation/20261005-彼之矛工程车建造与四足重炮.md) | art, assets, building, commander | 9/10 (90%) | 在LVL_CommanderMassPrototype的BiZhiMaoQA区由玩家验证B→7施工、固定底座四向移动和目标炮台跟随；攻击逻辑另行制定。 | 2026-10-05 |
| [ControlRig 机甲美术统一 — 制作与审核记录](../DevelopmentDocumentation/20261004-ControlRig机甲美术统一.md) | art, assets, rendering | 7/7 (100%) | 指挥官LOD说明已按2026-10-05用户指令勘误，当前总共三档；历史源保留，新的实际版本待审核。 | 2026-10-04 |
| [机枪枪口命中与弹道照明](../DevelopmentDocumentation/20260930-机枪枪口命中与弹道照明.md) | combat, commander, vfx | — | 玩家在LVL_CommanderMassPrototype验证两种地面兵种照明、全部机枪命中及密集交火清理。 | 2026-09-30 |
| [肉鸽卡牌数据表与实战选牌 — 技术方案](../DevelopmentDocumentation/肉鸽卡牌数据表与实战选牌.md) | combat, commander, performance, ui, vfx | 10/11 (91%) | 玩家在 LVL_CommanderMassPrototype 按 F4 选牌，核验光粒随机散布、错时上升和密度。 | 2026-09-28 |
| [三棵指挥官StateTree分层重构 — 技术方案与交付](../DevelopmentDocumentation/20260926-三棵指挥官StateTree分层重构.md) | building, commander, resources | 10/11 (91%) | 在 /Game/Maps/LVL_CommanderMassPrototype 按审核步骤确认三棵树的持续阶段、局部恢复和公共打断效果。 | 2026-09-28 |
| [Mass分帧寻路与避障稳定性](../DevelopmentDocumentation/20260923-Mass分帧寻路与避障稳定性.md) | commander, network, performance | 9/11 (82%) | 玩家在LVL_CommanderMassPrototype的MassNavRepair_GiftEdge确认R2效果。 | 2026-09-24 |
| [指挥官白模据点占领与建筑体系 — 技术方案](../DevelopmentDocumentation/20260914-指挥官白模据点占领与建筑体系.md) | building, commander, data, economy, map | 17/18 (94%) | 在已加载屋顶修复的原型地图验证据点出口、赠品清场与交矿点正常入厂；原包围和边界未验证项继续保留。 | 2026-09-24 |
| [指挥官双点传送技能 — 技术方案](../DevelopmentDocumentation/20260910-指挥官双点传送技能.md) | combat, commander, network, ship, ui, vfx, wingman | 8/8 (100%) | 在已加载新代码的 /Game/Maps/LVL_CommanderMassPrototype 的 TeleportGround 观察点验收落位与回源。 | 2026-09-24 |
| [玩家游骑兵开火与Excel升级配置](../DevelopmentDocumentation/20260920-玩家游骑兵开火与升级配置.md) | combat, input, network, vfx | 8/9 (89%) | 用户审核FireReview的枪口、弹道及缓冲后坐；批准后将已验证配置接到正式BP_GroundMech_Light。 | 2026-09-20 |
| [次级单位武器独立Excel维护 — 技术方案](../DevelopmentDocumentation/20260914-次级单位武器独立Excel维护.md) | combat, commander, data, wingman | 8/8 (100%) | 本次归并已交付；前次4项现有回归适配仍等待用户范围确认。 | 2026-09-14 |
| [地图资源密度涂绘与导出 — 技术方案与实施记录](../DevelopmentDocumentation/20260910-地图资源密度涂绘与导出.md) | data-pipeline, map-authoring, outpost, resource | 8/9 (89%) | 保存并重启旧 Editor，在隔离验证地图执行人工验收矩阵并记录证据。 | 2026-09-10 |
| [指挥官双机甲骨骼与武器挂点 — 技术方案](../DevelopmentDocumentation/20260906-指挥官双机甲骨骼与武器挂点.md) | assets, combat, commander, network, vfx | 7/12 (58%) | 完成主体、武器、四足/六足 FK 和 IK 控制，保留辅助结构 | 2026-09-07 |
| [指挥官 WM01 第二兵种与多 ISM 表现 — 技术方案](../DevelopmentDocumentation/20260904-指挥官WM01第二兵种与多ISM表现.md) | assets, combat, commander, network, ui | 9/12 (75%) | 在最终 WM01 资产和数据上运行获准的聚焦测试（本轮按要求停在测试阶段） | 2026-09-05 |
| [僚机无规则护航盘旋技能重构 — 开发文档](../DevelopmentDocumentation/20260904-僚机无规则护航盘旋技能重构.md) | combat, commander, network, ship, wingman | 11/13 (85%) | 向用户说明拟新增测试及文件，取得明确测试许可 | 2026-09-05 |
| [公共战局框架与三类角色接入 — 技术方案](../DevelopmentDocumentation/20260831-公共战局框架与三类角色接入.md) | assets, combat, commander, network, ship | 12/13 (92%) | 全部网络验收门通过：最终 NetworkGate 的 ACK P95=138.1ms 达标，但未标记硬跳变 1 次，仍为 FAIL | 2026-08-31 |

## 已完成

| 工作项 | 模块 | 任务 | 下一步 | 更新 |
|---|---|---|---|---|
| [巡天舰腹火炮接入](../DevelopmentDocumentation/20261126-巡天舰腹火炮.md) | combat, performance, presentation, ship, ui | — | — | 2026-12-07 |
| [巡天防空炮组接入](../DevelopmentDocumentation/20261128-巡天防空炮组.md) | combat, presentation, ship | 4/4 (100%) | — | 2026-11-29 |
| [GuLiStrike 美术规范 — 维护与验收台账](../DevelopmentDocumentation/GuLiStrike美术规范.md) | art, assets, rendering, vfx | 9/9 (100%) | 后续视觉资源按统一色库制作，持续维护功能色／资产例外和具体版本的审核证据。 | 2026-11-29 |
| [分格血条、飞船爆炸反馈与战斗表现性能](../DevelopmentDocumentation/20261127-分格血条与飞船爆炸反馈.md) | combat, presentation, ship, ui | — | — | 2026-11-28 |
| [巡天飞船 HUD 与 3C 正式接入](../DevelopmentDocumentation/20261126-巡天飞船HUD与3C.md) | combat, presentation, ship, ui | 5/5 (100%) | — | 2026-11-28 |
| [僚机预测飞控与碰撞](../DevelopmentDocumentation/20261124-僚机预测飞控与碰撞.md) | movement, network, ship, wingman | — | — | 2026-11-25 |
| [CS-P2P实现与本地PIE交付](../DevelopmentDocumentation/20261011-同阵营固定分配与混合P2P架构.md) | combat, commander, network | — | 本会话已按用户要求收尾，不继续自动推进；已知限制和未执行验收保留原记录。 | 2026-11-25 |
| [单位受击白光与摧毁爆炸 — 技术方案](../DevelopmentDocumentation/20260913-单位受击白光与摧毁爆炸.md) | combat, commander, resources, ship, vfx, wingman | 10/10 (100%) | — | 2026-11-25 |
| [已开发肉鸽牌与关系图对齐](../DevelopmentDocumentation/20261123-已开发肉鸽牌与关系图对齐.md) | art, combat, data, network, ui | — | — | 2026-11-23 |
| [游骑兵范围与持续增伤](../DevelopmentDocumentation/20261123-游骑兵范围与持续增伤.md) | combat, data, network | — | — | 2026-11-23 |
| [游骑兵肉鸽卡牌与武器解耦](../DevelopmentDocumentation/20261123-游骑兵肉鸽卡牌与武器解耦.md) | combat, data, network | — | — | 2026-11-23 |
| [肉鸽牌等级 GM 命令](../DevelopmentDocumentation/20261123-肉鸽牌等级GM命令.md) | combat, network | — | — | 2026-11-23 |
| [游骑兵分裂枪管与电磁技术](../DevelopmentDocumentation/20261122-游骑兵分裂枪管与电磁技术.md) | combat, network, presentation, ui | — | — | 2026-11-23 |
| [肉鸽牌关系图工具实施与交付](../DevelopmentDocumentation/20261109-肉鸽牌关系图工具.md) | combat, ui | — | — | 2026-11-23 |
| [游骑兵人工智能引擎与锁定 HUD](../DevelopmentDocumentation/20261122-游骑兵人工智能引擎锁定HUD.md) | combat, presentation, ui | — | — | 2026-11-22 |
| [五张肉鸽牌六层审核制作与交付](../DevelopmentDocumentation/20261120-五张肉鸽牌六层审核.md) | assets, ui | 3/3 (100%) | — | 2026-11-21 |
| [游骑兵无人生还大招试玩](../DevelopmentDocumentation/20261118-游骑兵无人生还大招试玩.md) | combat, input, map, performance, vfx | — | — | 2026-11-19 |
| [强化爆炸弹牌面与游骑兵图标会话结项](../DevelopmentDocumentation/20261118-强化爆炸弹牌面与游骑兵图标会话结项.md) | assets, ui | 6/6 (100%) | — | 2026-11-18 |
| [四张游骑兵肉鸽牌正式资源 — 实施与交付](../DevelopmentDocumentation/20261117-四张游骑兵肉鸽牌正式资源.md) | assets, ui | 6/6 (100%) | — | 2026-11-17 |
| [无人生还与爆破套餐牌面制作收尾](../DevelopmentDocumentation/20261117-无人生还与爆破套餐牌面制作收尾.md) | assets, ui | 5/5 (100%) | — | 2026-11-17 |
| [机枪与爆破弹尾迹修复](../DevelopmentDocumentation/20261113-机枪与爆破弹尾迹修复.md) | combat, vfx | 19/19 (100%) | — | 2026-11-16 |
| [矿车动作与双兵种开火表现 — 实施记录](../DevelopmentDocumentation/20261114-矿车动作与双兵种开火表现.md) | animation, art, combat, commander | 9/9 (100%) | 本轮实施与运行数据交付完成；玩家后续复核动作观感、双阵营灯和LOD切换。 | 2026-11-14 |
| [四足采矿车正式替换与阵营灯 — 实施与交付](../DevelopmentDocumentation/20261113-四足采矿车正式替换与阵营灯.md) | animation, art, assets, commander | 7/8 (88%) | 本轮交付完成；动作后续实现及运行证据见20261114矿车动作与双兵种开火表现。 | 2026-11-14 |
| [护盾交矿与先驱号兵营 — 实施记录](../DevelopmentDocumentation/20261112-护盾交矿与先驱号兵营.md) | building, navigation, resources | 6/6 (100%) | — | 2026-11-12 |
| [统一体型让路与接触传递](../DevelopmentDocumentation/20261111-统一体型让路与接触传递.md) | commander, performance | 7/7 (100%) | — | 2026-11-12 |
| [人墙让路来源修复](../DevelopmentDocumentation/20261111-人墙让路来源修复.md) | commander, network | 7/7 (100%) | — | 2026-11-12 |
| [矿簇旁两点往返修复](../DevelopmentDocumentation/20261111-矿簇旁两点往返修复.md) | commander, performance | 6/6 (100%) | — | 2026-11-12 |
| [Mass权威数据迁移与千单位对比](../DevelopmentDocumentation/20261111-Mass权威数据迁移与千单位对比.md) | commander, performance | 5/5 (100%) | — | 2026-11-12 |
| [Mass移动数据去重与批量读写 — 技术方案](../DevelopmentDocumentation/20261111-Mass移动数据去重与批量读写.md) | commander, performance | 5/5 (100%) | — | 2026-11-12 |
| [圆形障碍与限次侧绕 — 技术方案](../DevelopmentDocumentation/20261110-圆形障碍与限次侧绕.md) | commander, navigation, performance | 9/9 (100%) | — | 2026-11-12 |
| [开局交火网络同步量优化实施记录](../DevelopmentDocumentation/20261109-开局交火网络同步量优化.md) | network, performance | 7/7 (100%) | — | 2026-11-09 |
| [爆炸范围对齐与强化爆炸弹 — 实施与交付](../DevelopmentDocumentation/20261109-爆炸范围对齐与强化爆炸弹.md) | combat, network, ui, vfx | 4/5 (80%) | — | 2026-11-09 |
| [游骑兵初始弹与三张肉鸽卡 — 实施与交付](../DevelopmentDocumentation/20261108-游骑兵初始弹与三张肉鸽卡.md) | combat, network, ui, vfx | — | — | 2026-11-09 |
| [游骑兵按键定向闪现与惯性拖拽动画 — 实施记录](../DevelopmentDocumentation/20261107-游骑兵按键定向闪现与惯性拖拽动画.md) | movement, presentation | 11/11 (100%) | — | 2026-11-08 |
| [游骑兵跑步与闪现动画 — 实施记录](../DevelopmentDocumentation/20261104-游骑兵跑步与闪现动画.md) | movement, presentation | — | — | 2026-11-08 |
| [游骑兵全向提速与腿甲明暗 — 实施记录](../DevelopmentDocumentation/20261104-游骑兵全向提速与腿甲明暗.md) | movement, presentation | — | — | 2026-11-08 |
| [游骑兵转腿走位 — 实施记录](../DevelopmentDocumentation/20261104-游骑兵转腿走位.md) | input, movement, network, presentation | — | — | 2026-11-08 |
| [姿态同步与交互卡顿优化 — 实施记录](../DevelopmentDocumentation/20261105-姿态同步与交互卡顿优化.md) | commander, navigation, network, performance, resource | 9/9 (100%) | — | 2026-11-05 |
| [游骑兵3C优化 — 实施记录](../DevelopmentDocumentation/20261103-游骑兵3C优化.md) | camera, input, movement, network, presentation | 12/12 (100%) | — | 2026-11-04 |
| [游骑兵HUD正式接入](../DevelopmentDocumentation/20261102-游骑兵HUD正式接入.md) | combat, performance, presentation, ui | 6/7 (86%) | — | 2026-11-03 |
| [灼烧卡牌与能力系统解耦 — 实施记录](../DevelopmentDocumentation/20261028-灼烧卡牌与能力系统解耦.md) | combat, network, ui, vfx | 11/14 (79%) | — | 2026-11-03 |
| [游骑兵肉鸽与折射子弹 — 实施记录](../DevelopmentDocumentation/20261028-游骑兵肉鸽与折射子弹.md) | combat, network, ui, vfx | 9/10 (90%) | — | 2026-11-03 |
| [游骑兵逐发上身摆动 — 技术方案与交付](../DevelopmentDocumentation/20261028-游骑兵逐发上身摆动.md) | animation, combat | 7/7 (100%) | — | 2026-10-30 |
| [旧游骑兵模型退役与路由清理 — 实施记录](../DevelopmentDocumentation/20261028-旧游骑兵模型退役与路由清理.md) | combat, network, vfx | — | 日常路由遵循当前4001与正式角色引用；既有夹具源码在后续获准构建时编译。 | 2026-10-28 |
| [游骑兵 MechaDestroyer 替换与风格化 — 实施记录](../DevelopmentDocumentation/20261023-游骑兵MechaDestroyer替换与风格化.md) | art, combat | 12/12 (100%) | 本会话已完成归档，后续调整按新反馈另立增量。 | 2026-10-26 |
| [重防号悬浮与GPU引擎喷流](../DevelopmentDocumentation/20260929-重防号悬浮与GPU引擎喷流.md) | commander, performance, presentation | — | 玩家在LVL_CommanderMassPrototype以300m/700m移动与攻击，检查第二档持续显示及总览隐藏/返回恢复；无需再次编译。 | 2026-10-26 |
| [单颗矿石采空与异步导航恢复 — 实施记录](../DevelopmentDocumentation/20261024-单颗矿石采空与异步导航恢复.md) | commander, navigation, performance, resource | 9/9 (100%) | — | 2026-10-24 |
| [3米整数格地面导航 — 实施记录](../DevelopmentDocumentation/20261022-3米整数格地面导航.md) | commander, navigation, network, performance | 14/14 (100%) | — | 2026-10-23 |
| [十四模型配色参考与三视图 A_v3 — 参考审核交付](../DevelopmentDocumentation/20261008-十四模型配色参考与三视图A_v3.md) | art, assets, rendering | 6/9 (67%) | 最终模型观感沿统一目录的实际UE画廊与Mass地图确认，不重复本旧参考阶段。 | 2026-10-09 |
| [十三模型配色参考与三视图 A_v2 — 参考审核交付](../DevelopmentDocumentation/20261008-十三模型配色参考与三视图A_v2.md) | art, assets, rendering | 6/9 (67%) | 最终模型观感沿统一目录的实际UE画廊与Mass地图确认，不重复本旧参考阶段。 | 2026-10-09 |
| [SSF建筑美术统一与三档LOD](../DevelopmentDocumentation/20261005-SSF建筑美术统一与三档LOD.md) | art, assets, rendering | 11/11 (100%) | 本轮资产制作与交付已验收；后续游戏接入或新版本改造另按用户任务执行。 | 2026-10-07 |
| [指挥官三档LOD纠正与资源迁移](../DevelopmentDocumentation/20261005-指挥官三档LOD纠正与资源迁移.md) | art, assets, commander, rendering | 12/12 (100%) | — | 2026-10-05 |
| [飞行物批量启停同步与实际时间网络预算 — 实施记录](../DevelopmentDocumentation/20261004-飞行物批量启停同步与实际时间网络预算.md) | combat, commander, network, performance, ship, wingman | 6/7 (86%) | 补齐同负载旧版差值、原生60/120Hz和未覆盖的视觉与重连矩阵。 | 2026-10-05 |
| [指挥官三档镜头与总览LOD — 实施与交付](../DevelopmentDocumentation/20260930-指挥官三档镜头与总览LOD.md) | commander, performance, ui | 8/9 (89%) | 玩家在LVL_CommanderMassPrototype以300m/700m移动与攻击，检查第二档持续显示及总览隐藏/返回恢复；无需再次编译。 | 2026-10-05 |
| [指挥官统一三级LOD — 实施与接入约定](../DevelopmentDocumentation/20260929-指挥官统一三级LOD.md) | commander, performance | 8/10 (80%) | 玩家在LVL_CommanderMassPrototype以300m/700m移动与攻击，检查第二档持续显示及总览隐藏/返回恢复；无需再次编译。 原100台完整人数、多World和性能验证仍独立待定。 | 2026-10-05 |
| [肉鸽卡牌单行文案与高亮 — 实施记录](../DevelopmentDocumentation/20260929-肉鸽卡牌单行文案与高亮.md) | commander, ui | 6/7 (86%) | 在LVL_CommanderMassPrototype重新进入游戏按F4，复验单位、属性、黄色粗体和不同窗口比例的单行显示。 | 2026-10-05 |
| [F4肉鸽卡牌重选 — 实施记录](../DevelopmentDocumentation/20260929-F4肉鸽卡牌重选.md) | combat, commander, ui | 6/6 (100%) | 重新打开源码版编辑器，在LVL_CommanderMassPrototype按F4验证重选、无其他牌提示和确认流程。 | 2026-10-05 |
| [重防号导弹解锁与肉鸽卡牌 — 技术方案](../DevelopmentDocumentation/20260929-重防号导弹解锁与肉鸽卡牌.md) | art, combat, commander, performance, ui | 9/12 (75%) | 玩家直接进入LVL_CommanderMassPrototype复查v3射程、爆炸/预警和烟迹；无需候选命令，完整运行与性能实测仍待反馈。 | 2026-10-05 |
| [Mass无骨骼动画与远距离持续显示](../DevelopmentDocumentation/20260929-Mass无骨骼动画与远距离持续显示.md) | combat, commander, performance, presentation, ui | — | 启动源码版编辑器加载已构建的模块，在现有Mass地图完成实机验收与性能采样。 | 2026-10-05 |
| [提速单位坡面卡住与子弹提前显示修复](../DevelopmentDocumentation/20260928-提速单位坡面卡住与子弹提前显示修复.md) | combat, commander, vfx | — | 在LVL_CommanderMassPrototype通过F4叠加五张机动卡，框选重防号上坡并观察交战弹道，完成玩家效果验收。 | 2026-10-05 |
| [重防号能力卡 — 六层视差与可编辑文案交付](../DevelopmentDocumentation/20260926-重防号塔罗风视差卡牌复刻验证.md) | assets, rendering, ui | 7/9 (78%) | 用户在LVL_WarMachineTarotReview核验三张新牌面、极限偏转与既有两次点击流程。 | 2026-10-05 |
| [Mass历史插值与三倍速度纠偏](../DevelopmentDocumentation/20260923-Mass历史插值与三倍速度纠偏.md) | commander, movement, network, performance | 13/15 (87%) | 定位位置队列长等待中引擎补额、保守预留与命令状态屏障的占比；独立追查导航单步跳点，保留晚加入/重连及紧急状态专项验收。 | 2026-10-05 |
| [导航内存优化与对局容量预算](../DevelopmentDocumentation/20260922-导航内存优化与对局容量预算.md) | navigation, performance | 11/13 (85%) | 玩家核对连续纠偏与HUD；服务端异常XY位移、姿态供给及专服容量测量继续后续处理。 | 2026-10-05 |
| [三张视差3D卡牌交互演示 — 技术方案](../DevelopmentDocumentation/20260922-三张视差3D卡牌交互演示.md) | presentation, ui, vfx | 9/10 (90%) | 在 LVL_CardRevealDemo 体验两次点击流程、±12° 悬停以及窗口失焦回正，确认视觉与手感。 | 2026-10-05 |
| [指挥官部队StateTree接入与特殊任务退役 — 技术方案](../DevelopmentDocumentation/20260921-指挥官部队StateTree接入与特殊任务退役.md) | building, commander, resources | 10/13 (77%) | 在LVL_CommanderMassPrototype补齐矿位、施工、改令及通道异常矩阵，再完成新逻辑10/30台负载与30分钟性能验收，并收集玩家效果反馈。 | 2026-10-05 |
| [游骑兵辅助瞄准 — 技术方案](../DevelopmentDocumentation/20260921-游骑兵辅助瞄准.md) | combat, data, ground-mech, input | 6/7 (86%) | 玩家在既有FireReview观察射向修正、最近目标切换、离圈自由瞄准及鼠标位置不变。 | 2026-10-05 |
| [玩家游骑兵与Mass单位立体碰撞 — 技术方案与实施记录](../DevelopmentDocumentation/20260920-玩家游骑兵与Mass单位立体碰撞.md) | movement, navigation, network, performance | 14/16 (88%) | 完成Listen/Dedicated真实接触验收并记录仍未覆盖的视觉与网络条件。 | 2026-10-05 |
| [Ship僚机战斗表现、HUD与相机调整 — 技术方案](../DevelopmentDocumentation/20260910-Ship僚机战斗表现HUD与相机调整.md) | combat, ship, ui, vfx, wingman | — | 在交互式源码Editor中补做三种目标分辨率、分屏、贴地绕山、Listen/Dedicated/Late Join及10枚齐射GPU/Bounds截图验收。 | 2026-10-05 |
| [绿色引导线实时连接优化 — 技术方案](../DevelopmentDocumentation/绿色引导线实时连接优化.md) | commander, ui | 9/9 (100%) | — | 2026-10-04 |
| [先驱号步态减速与移动点击精度 — 实施记录](../DevelopmentDocumentation/20261003-先驱号步态减速与移动点击精度.md) | art, commander, rendering | 6/6 (100%) | — | 2026-10-04 |
| [先驱号 VAT 导入与 Q 召唤接入 — 实施记录](../DevelopmentDocumentation/20261003-先驱号VAT导入与Q召唤接入.md) | art, assets, combat, commander, data, rendering | 8/8 (100%) | — | 2026-10-04 |
| [RSG 六足机器人美术统一 — 制作与审核记录](../DevelopmentDocumentation/20261003-RSG六足机器人美术统一.md) | art, assets, rendering | 10/10 (100%) | — | 2026-10-03 |
| [不可达移动指令拒绝与原状态保留 — 技术方案](../DevelopmentDocumentation/不可达移动指令拒绝与原状态保留.md) | commander, navigation, network | 9/10 (90%) | — | 2026-10-02 |
| [指挥官坡面导航过滤与精度修正 — 技术方案](../DevelopmentDocumentation/指挥官坡面导航过滤与精度修正.md) | commander, navigation | 10/13 (77%) | — | 2026-10-02 |
| [导航连通性烘焙校验 — 技术方案](../DevelopmentDocumentation/导航连通性烘焙校验.md) | commander, navigation | 8/8 (100%) | — | 2026-10-02 |
| [Mass陡坡绕行与停滞恢复](../DevelopmentDocumentation/20261001-Mass陡坡绕行与停滞恢复.md) | commander, navigation | 8/10 (80%) | — | 2026-10-02 |
| [指挥官海岛与7×7据点改造 — 技术方案](../DevelopmentDocumentation/20261001-指挥官海岛与7x7据点改造.md) | art, assets, commander, resources | 13/14 (93%) | — | 2026-10-02 |
| [2.3公里战斗海岛UE导入—制作与验证记录](../DevelopmentDocumentation/20261001-战斗海岛UE导入.md) | art, assets | 8/9 (89%) | — | 2026-10-02 |
| [重防号战斗射程优化](../DevelopmentDocumentation/20261001-重防号战斗射程优化.md) | combat, commander | 6/6 (100%) | — | 2026-10-01 |
| [机枪10度随机弹道 — 技术方案](../DevelopmentDocumentation/20260930-机枪10度随机弹道.md) | combat, commander | 7/7 (100%) | — | 2026-10-01 |
| [Mass选择圈同步与软避障修正 — 技术方案](../DevelopmentDocumentation/20260930-Mass选择圈同步与软避障修正.md) | commander, navigation, ui | 8/8 (100%) | — | 2026-09-30 |
| [重防号航母式转向表现](../DevelopmentDocumentation/20260930-重防号航母式转向表现.md) | commander, performance, presentation | 8/8 (100%) | — | 2026-09-30 |
| [重防号Q每圈60发分批引导 — 技术方案](../DevelopmentDocumentation/20260930-重防号Q每圈60发分批引导.md) | combat, commander, ui | 8/8 (100%) | — | 2026-09-30 |
| [Ship导入与扫荡者重防号风格重制 — 实施](../DevelopmentDocumentation/20260916-Ship导入与扫荡者重防号风格重制.md) | combat, commander, rendering, ship | 7/10 (70%) | 继续实战轰炸、僚机死亡、机械姿态和完整性能验收。 | 2026-09-29 |
| [FireReview双阵营靶场与敌方描边 — 技术方案](../DevelopmentDocumentation/20260921-FireReview双阵营靶场与敌方描边.md) | combat, commander, ground-mech, presentation | 9/9 (100%) | 玩家在/Game/Maps/LVL_GroundMech_FireReview确认两队待命、敌方红色描边及受击销毁效果。 | 2026-09-21 |
| [统一特效目录与ID引用 — 技术方案](../DevelopmentDocumentation/20260921-统一特效目录与ID引用.md) | combat, vfx | 6/6 (100%) | — | 2026-09-21 |
| [游骑兵动画蓝图与空中战斗 — 技术方案](../DevelopmentDocumentation/20260921-游骑兵动画蓝图与空中战斗.md) | animation, combat, ground-mech | 8/8 (100%) | 按后续实际使用反馈调整；未覆盖专项和容量条视觉终验见本文边界。 | 2026-09-21 |
| [游骑兵火箭跳 — 实施与验证](../DevelopmentDocumentation/20260920-游骑兵火箭跳.md) | combat, input, network, ui, vfx | 9/9 (100%) | 容量条单独视觉终验及未覆盖专项保留在验收边界；后续按实际反馈调整。 | 2026-09-21 |
| [机枪子弹统一受击特效 — 实施与验证](../DevelopmentDocumentation/20260920-机枪子弹统一受击特效.md) | combat, vfx | 8/8 (100%) | — | 2026-09-21 |
| [星际UI拆解与指挥官界面重构 — 技术方案](../DevelopmentDocumentation/20260920-星际UI拆解与指挥官界面重构.md) | commander, ui | 9/10 (90%) | 补齐运输全阶段界面、重连后头像交互的人工验收；既有血条断言不在本轮修改范围。 | 2026-09-21 |
| [玩法地图对齐Demo光照](../DevelopmentDocumentation/20260918-玩法地图对齐Demo光照.md) | art, rendering | 6/7 (86%) | 用户查看实际PIE截图确认明暗；重防号拥挤按独立诊断决定后续实施范围。 | 2026-09-21 |
| [游戏对象与效果统一缩放至0.2倍 — 实施记录](../DevelopmentDocumentation/20260918-游戏对象与效果统一缩放至0.2倍.md) | building, combat, commander, economy, navigation, network, ship, ui, vfx, wingman | 10/13 (77%) | 继续其余0.2倍真实运行门禁（Mass、Ship/僚机、建造、空运、护盾占领传送）及用户视觉验收 | 2026-09-21 |
| [松树林原地图全资源风格重构 — 实施记录](../DevelopmentDocumentation/20260918-松树林原地图全资源风格重构.md) | art, assets, rendering | 11/11 (100%) | 等待用户审核原Demo_Map整图；按反馈修订，动态录像、GPU性能及编辑器崩溃根因不冒充已验证。 | 2026-09-21 |
| [Q导弹圆面打击与赠品建筑防卡死 — 技术方案](../DevelopmentDocumentation/20260918-Q导弹圆面打击与赠品建筑防卡死.md) | building, combat, commander | 8/9 (89%) | 定位原LogUtils错误的实际调用者；复核工程车辆/玩家清场、受阻改选及边界越程等未覆盖行为。 | 2026-09-21 |
| [松树林与三单位同场景对照 — 试摆记录](../DevelopmentDocumentation/20260917-松树林与三单位同场景对照.md) | art, assets, rendering | 11/13 (85%) | 在WORK-20260918-002完成原地图全资源适配与整图终验。 | 2026-09-21 |
| [GuLiStrike 自然地编资源包 — 制作与验收](../DevelopmentDocumentation/20260917-自然地编资源包.md) | art, assets, rendering | 6/9 (67%) | 用户审核v3工艺及外形参考后，以图集和卡片制作六件Blender代表样板。 | 2026-09-21 |
| [僚机对地轰炸动漫爆炸样板 — 实施与验收](../DevelopmentDocumentation/20260916-僚机对地轰炸动漫爆炸样板.md) | combat, vfx, wingman | 5/7 (71%) | 用户先在 UE 评审视觉；随后补齐稳定 GPU 对照、尺寸精测和真实客户端/专用服务器验收。 | 2026-09-21 |
| [指挥官相机稳定巡航 — 技术方案](../DevelopmentDocumentation/20260904-指挥官相机稳定巡航.md) | commander, network, ship | 11/12 (92%) | 完成30/60/120 FPS、三臂长、16:9/超宽屏、18.5°坡道、50.5°坑壁、四角与小地图跳转的人工PIE矩阵 | 2026-09-21 |
| [僚机世界空间近距编队与租约恢复 — 技术方案](../DevelopmentDocumentation/20260904-僚机世界空间近距编队与租约恢复.md) | network, ship, wingman | 8/10 (80%) | 在优化配置复跑完整 GuLiStrike.Wingman：DebugGame 已执行 79 项，仅既有 H4000 ServerValidator 性能预算失败 | 2026-09-21 |
| [指挥官与飞船共享 HUD 及 Ship UI v1 — 技术方案](../DevelopmentDocumentation/20260902-指挥官与飞船共享HUD及Ship UI v1.md) | assets, commander, network, ship, ui | 20/25 (80%) | 保留 Commander 全部既有数据、输入、MiniMap、Tooltip 和生命周期行为 | 2026-09-21 |
| [指挥官相机、编队导航与移动射击优化 — 技术方案](../DevelopmentDocumentation/20260901-指挥官相机编队导航与移动射击优化.md) | building, combat, commander, ui | 12/16 (75%) | 完成Server target构建；Launcher版UE5.7明确拒绝Server targets are not currently supported from this engine distribution，属于环境限制，需要源码版引擎或支持Server的发行环境 | 2026-09-21 |
| [指挥官小兵表现层两阶段性能优化 — 技术方案](../DevelopmentDocumentation/20260829-指挥官小兵表现层两阶段性能优化.md) | assets, commander, data-pipeline, network, ui | 8/18 (44%) | 实例到镜头实际距离 100000cm ± 1cm 的精确硬切边界 | 2026-09-21 |
| [指挥官 3C、Soldier 数据化与运行时 GM 调参 — 开发文档](../DevelopmentDocumentation/20260828-指挥官3C与运行时GM调参.md) | commander, data-pipeline, network, ship, ui | 9/10 (90%) | 在有画面的 PIE 中完成人工体验矩阵：四档相机高度、边角点选、25/50/100 人复杂导航、连续 Q/E 旋转与小地图点击 | 2026-09-21 |
| [GuLiStrike：Mass 双端同步架构草案 — 技术方案](../DevelopmentDocumentation/20260827-Mass双端同步架构草案.md) | assets, commander, network, ui | 42/46 (91%) | 协议版本/纪元拒绝门控已实现；仍需制造一次 v0.2/v0.3 不匹配连接并保存明确拒绝日志，完成后才勾选 | 2026-09-21 |
| [数据管线：Excel 配置飞船数值 — 技术方案](../DevelopmentDocumentation/20260821-数据管线Excel配置.md) | assets, data-pipeline, ship | 15/15 (100%) | 无头 JSON→DataTable 导入对 FText/嵌套 FVector 的兼容性 → 降级 CSV 后端（导出脚本双格式输出） | 2026-09-21 |
| [指挥官部队操作与特殊任务系统 — 技术方案](../DevelopmentDocumentation/20260920-指挥官部队操作与特殊任务系统.md) | building, commander, resources | 7/7 (100%) | — | 2026-09-20 |
| [轻型装甲地面玩家接入](../DevelopmentDocumentation/20260919-轻型装甲地面玩家接入.md) | art, combat, input, network | 8/8 (100%) | — | 2026-09-19 |
| [两组机甲资源风格统一参考 — 制作记录](../DevelopmentDocumentation/20260919-两组机甲资源风格统一参考.md) | art, assets, rendering | 7/8 (88%) | 查看整批UE展示；后续按反馈处理外观，性能和武器玩法另行接入。 | 2026-09-19 |
| [重防号导弹范围与特效调整](../DevelopmentDocumentation/20260919-重防号导弹范围与特效调整.md) | combat, commander, data, vfx | — | — | 2026-09-19 |
| [重防号模型大小适配](../DevelopmentDocumentation/20260919-重防号模型大小适配.md) | commander, data, navigation, performance | — | — | 2026-09-19 |
| [Mass单位体型与最小净距 — 运行时开发](../DevelopmentDocumentation/20260919-Mass单位体型与最小净距.md) | commander, data, navigation, performance | 12/12 (100%) | 已按用户指示撤回算法，转入WORK-20260919-002重防号模型大小适配。 | 2026-09-19 |
| [指挥官单位体型与避障距离配置及接入分析](../DevelopmentDocumentation/20260918-指挥官单位体型与避障距离配置及接入分析.md) | commander, data, navigation | 5/5 (100%) | 后续先接入体型数据和合法生成，再完成Mass位置约束、工程车双向参与及显示预测限幅。 | 2026-09-18 |
| [重防号Q导弹与通用地面预警 — 实施与验证](../DevelopmentDocumentation/20260917-重防号Q导弹与通用地面预警.md) | combat, commander, network, ui, vfx | 8/8 (100%) | 单独处理两项既有回归失败；本次功能与崩溃修复已交付。 | 2026-09-17 |
| [Ship剩余四组件贴图与框线制作 — 实施与审核](../DevelopmentDocumentation/20260917-Ship剩余四组件贴图与框线制作.md) | art, assets, ship | 6/6 (100%) | 查看实际交付总览；现有舰体bottom_mid_0缺失和六个组件未配兼容槽位留作独立玩法工作。 | 2026-09-17 |
| [Ship第三批支援组件贴图与框线制作 — 实施与审核](../DevelopmentDocumentation/20260917-Ship第三批支援组件贴图与框线制作.md) | art, assets, ship | 6/6 (100%) | 查看实际交付总览；现有舰体bottom_mid_0缺失和六个组件未配兼容槽位留作独立玩法工作。 | 2026-09-17 |
| [Ship第二批三组件贴图与框线制作 — 实施与审核](../DevelopmentDocumentation/20260917-Ship第二批三组件贴图与框线制作.md) | art, assets, ship | 6/6 (100%) | 查看实际交付总览；现有舰体bottom_mid_0缺失和六个组件未配兼容槽位留作独立玩法工作。 | 2026-09-17 |
| [Ship三组件风格样板制作 — 实施与审核](../DevelopmentDocumentation/20260917-Ship三组件风格样板制作.md) | art, assets, ship | 12/12 (100%) | 查看实际交付总览；现有舰体bottom_mid_0缺失和六个组件未配兼容槽位留作独立玩法工作。 | 2026-09-17 |
| [进度面板分类筛选与文档分类元数据 — 技术方案](../DevelopmentDocumentation/20260917-进度面板分类筛选与文档分类元数据.md) | project | 8/8 (100%) | — | 2026-09-17 |
| [Ship动漫低模风格Blender样板 — 制作与交付](../DevelopmentDocumentation/20260916-Ship动漫低模风格Blender样板.md) | art, assets, ship | 4/4 (100%) | 等待用户美术评审；后续UE材质适配与模型替换另按确认范围实施。 | 2026-09-16 |
| [GPU渲染降耗 — 技术方案与实施](../DevelopmentDocumentation/20260916-GPU渲染降耗.md) | commander, performance, wingman | 9/9 (100%) | 继续归因未下降的ShadowDepths；后续实机游玩关注FXAA远距闪烁和快速转镜头下的Lumen收敛。 | 2026-09-16 |
| [据点交矿点落点与大规模避让修复 — 技术记录](../DevelopmentDocumentation/20260916-据点交矿点落点与大规模避让修复.md) | building, commander, navigation, performance | 7/7 (100%) | — | 2026-09-16 |
| [客户端 CPU 增量维护与 10Hz 刷新](../DevelopmentDocumentation/20260915-客户端CPU增量维护与10Hz刷新.md) | commander, network, performance, ui | 12/12 (100%) | — | 2026-09-16 |
| [导航预烘焙与哈希判新 — 技术方案](../DevelopmentDocumentation/20260915-导航预烘焙与哈希判新.md) | commander, navigation, performance, resources | 11/11 (100%) | — | 2026-09-15 |
| [指挥官姿态预测差分压缩与性能对比 — 技术方案](../DevelopmentDocumentation/20260915-指挥官姿态预测差分压缩与性能对比.md) | commander, network, performance | 9/9 (100%) | — | 2026-09-15 |
| [指挥官10Hz权威循环与移动容量压测 — 技术方案](../DevelopmentDocumentation/20260915-指挥官10Hz权威循环与移动容量压测.md) | commander, network, performance | 8/8 (100%) | 后续先解决初始名册分片与姿态带宽预算，再以打包分机、长时多轮条件复测部署容量。 | 2026-09-15 |
| [Ship组件能力与指挥官技能去GAS重构 — 实施记录](../DevelopmentDocumentation/20260914-Ship组件能力与指挥官技能去GAS重构.md) | combat, commander, network, ship, wingman | 8/8 (100%) | — | 2026-09-15 |
| [僚机短激光与炮弹池 — 技术方案](../DevelopmentDocumentation/20260914-僚机短激光与炮弹池.md) | combat, vfx, wingman | 7/7 (100%) | 后续另行处理既有失败断言；独立GPU计时与强制扩容未纳入本次实测。 | 2026-09-14 |
| [Soldiers统一单位与全局法术场及矿车调度](../DevelopmentDocumentation/20260913-Soldiers统一单位与全局法术场及矿车调度.md) | combat, commander, data, resources, ship | 7/7 (100%) | 单独维护旧网络包预算和Ship快照测试夹具；跟踪场外绕矿簇减速及已有距离场ensure。 | 2026-09-13 |
| [激光采矿与矿车进出厂](../DevelopmentDocumentation/20260913-激光采矿与矿车进出厂.md) | resources | 6/6 (100%) | 等待矿车受击专项测试范围确认；保留距离场渲染警告供后续定位。 | 2026-09-13 |
| [Ship僚机对地轰炸与对空盘旋攻击 — 技术方案](../DevelopmentDocumentation/20260907-Ship僚机对地轰炸与对空盘旋攻击.md) | commander, network, ship, ui, wingman | 12/12 (100%) | — | 2026-09-13 |
| [ShipComponent正式部件蓝图 — 制作与迁移](../DevelopmentDocumentation/20260912-ShipComponent正式部件蓝图.md) | assets, ship | 6/6 (100%) | — | 2026-09-12 |
| [空战测试关卡远端地面单位 — 实施](../DevelopmentDocumentation/20260912-空战测试关卡远端地面单位.md) | commander, level, ship | 4/4 (100%) | 在原地图直接PIE体验；可在GroundUnits文件夹调整小队位置、数量和间距。 | 2026-09-12 |
| [通用敌方描边与普通PIE僚机跳变修复 — 技术方案](../DevelopmentDocumentation/20260912-通用敌方描边与普通PIE僚机跳变修复.md) | network, presentation, ship, wingman | 4/4 (100%) | 用户直接PIE复核手感；旧Coordinator限制测试迁移需另获授权，公网长期丢包表现未验证。 | 2026-09-12 |
| [僚机玩法门精简 — 技术方案](../DevelopmentDocumentation/20260912-僚机玩法门精简.md) | movement, networking, presentation, wingman | 8/8 (100%) | 待用户授权后更新已删除射程/归队门、v7金样和旧Pawn攻击状态的测试预期。 | 2026-09-12 |
| [僚机视觉插值与远端缓冲 — 技术方案](../DevelopmentDocumentation/20260912-僚机视觉插值与远端缓冲.md) | networking, presentation, wingman | 9/9 (100%) | 更新旧 `PerMemberAirGroundAttackExecution` 的空/地攻击状态预期后，重跑完整Pawn套件。 | 2026-09-12 |
| [红蓝矿棋盘与自动采矿闭环 — 技术方案](../DevelopmentDocumentation/20260911-红蓝矿棋盘与自动采矿闭环.md) | commander, economy, map, navigation, network | 15/15 (100%) | — | 2026-09-12 |
| [Ship 僚机对空攻击—盘旋冷却循环 — 技术方案](../DevelopmentDocumentation/20260911-Ship僚机对空攻击盘旋冷却循环.md) | combat, network, ship, wingman | 5/5 (100%) | — | 2026-09-11 |
| [飞船骨骼部件与Socket保留 — 技术方案](../DevelopmentDocumentation/20260911-飞船骨骼部件与Socket保留.md) | assets, combat, ship | 7/7 (100%) | — | 2026-09-11 |
| [Ship 僚机三维往返缠斗与随机转向 — 技术方案与验证](../DevelopmentDocumentation/20260907-Ship僚机三维往返缠斗与随机转向.md) | combat, commander, network, ship, wingman | — | — | 2026-09-11 |
| [双矿单位矿模型 UE 导入](../DevelopmentDocumentation/20260910-双矿单位矿模型UE导入.md) | art, economy | 5/5 (100%) | 用户在UE中审核资源；后续另行确认矿量与采矿状态接入。 | 2026-09-10 |
| [双矿单位矿模型与 Blender 审核](../DevelopmentDocumentation/20260910-双矿单位矿模型与Blender审核.md) | art, economy | 7/7 (100%) | UE导入已按后续指令交付，用户可在UE中继续审核造型、材质和尺度。 | 2026-09-10 |
| [僚机飞行尾焰与拖尾 — 实施记录](../DevelopmentDocumentation/20260910-僚机飞行尾焰与拖尾.md) | ship, vfx, wingman | 7/7 (100%) | — | 2026-09-10 |
| [Ship僚机俯冲轰炸门槛简化 — 技术方案](../DevelopmentDocumentation/20260909-Ship僚机俯冲轰炸门槛简化.md) | combat, network, ship, wingman | 6/6 (100%) | — | 2026-09-09 |
| [Ship 僚机客户端 Pawn 与逐架 StateTree 全面重构 — 技术方案](../DevelopmentDocumentation/20260909-Ship僚机客户端Pawn与逐架StateTree重构.md) | ai, combat, network, ship, wingman | 8/8 (100%) | 后续另立空战射界循环工作项，使持续目标场景的25个成员均完成至少两轮有效开火。 | 2026-09-09 |
| [资源加工厂正式模型与门动画 — 实施记录](../DevelopmentDocumentation/20260909-资源加工厂正式模型与门动画.md) | art, building | 13/13 (100%) | 使用 BP_ResourceProcessingFactory 的公开接口，后续另行接入建造菜单和加工玩法。 | 2026-09-09 |
| [Ship 僚机空地统一匈牙利自动选敌 — 技术方案](../DevelopmentDocumentation/20260908-Ship僚机空地统一匈牙利自动选敌.md) | combat, network, ship, wingman | 8/8 (100%) | — | 2026-09-09 |
| [Ship 空中部队原型关卡与三倍航速 — 技术方案与验证](../DevelopmentDocumentation/20260908-Ship空中部队原型关卡与三倍航速.md) | data-pipeline, level, navigation, ship, wingman | 13/13 (100%) | — | 2026-09-08 |
| [僚机体系、空中三维导航与客户端校验转发 — 技术方案](../DevelopmentDocumentation/20260902-僚机体系与空中三维导航.md) | combat, commander, network, ship, wingman | — | — | 2026-09-07 |
| [指挥官武器特效与独立法术场 — 技术方案](../DevelopmentDocumentation/20260905-指挥官武器特效与独立法术场.md) | commander, network, ship, vfx, wingman | 10/10 (100%) | — | 2026-09-06 |
| [据点巨构导入与占位替换 — 技术方案](../DevelopmentDocumentation/20260905-据点巨构导入与占位替换.md) | assets, building | 8/8 (100%) | — | 2026-09-05 |
| [WM01 程序化六足行走动画 — Blender 到 UE 完整管线教程](../DevelopmentDocumentation/20260826-WM01程序化六足行走动画-Blender到UE管线教程.md) | assets, commander, learning, network | — | — | 2026-09-05 |
| [Mass 框架启用与源码导读（UE 5.7）](../DevelopmentDocumentation/20260824-Mass框架启用与源码导读.md) | assets, combat, commander, network, wingman | — | — | 2026-09-05 |
| [飞船世界空间环绕 HUD 与技能准星 — 技术方案](../DevelopmentDocumentation/20260904-飞船世界空间环绕HUD与技能准星.md) | combat, commander, ship, ui, wingman | 8/8 (100%) | — | 2026-09-04 |
| [指挥官与游骑兵最小建造系统 — 技术方案](../DevelopmentDocumentation/20260903-指挥官与游骑兵最小建造系统.md) | building, combat, commander, network, ui | 10/10 (100%) | — | 2026-09-03 |
| [飞船 GAS 与僚机技能归属 — 开发文档](../DevelopmentDocumentation/20260902-飞船GAS与僚机技能归属.md) | combat, commander, network, ship, wingman | 15/16 (94%) | — | 2026-09-03 |
| [移动命令自由扩散与静态寻路线 — 技术方案](../DevelopmentDocumentation/20260901-移动命令自由扩散与静态寻路线.md) | combat, commander, network, ship, ui | 17/21 (81%) | — | 2026-09-01 |
| [小兵扫射与可扩展技能桥接 — 技术方案](../DevelopmentDocumentation/20260901-小兵扫射与指挥官GAS桥接.md) | commander, data-pipeline, network, ship, ui | 10/10 (100%) | — | 2026-09-01 |
| [指挥官精确选兵与快捷提示栏 — 技术方案](../DevelopmentDocumentation/20260831-指挥官精确选兵与快捷提示栏.md) | commander, ui | 15/15 (100%) | — | 2026-09-01 |
| [小兵客户端先行移动拖拽诊断 — 技术方案与证据](../DevelopmentDocumentation/20260831-小兵客户端先行移动拖拽诊断.md) | combat, commander, network, ship, ui | 9/9 (100%) | — | 2026-09-01 |
| [指挥官脚环优化与兵种面板 — 技术方案](../DevelopmentDocumentation/20260830-指挥官脚环优化与兵种面板.md) | combat, commander, network, ui | 9/9 (100%) | — | 2026-09-01 |
| [指挥官 UI 与小兵血条视觉设计：开发文档](../DevelopmentDocumentation/20260829-指挥官UI与小兵血条视觉设计.md) | assets, commander, data-pipeline, network, ui | 8/8 (100%) | — | 2026-08-31 |
| [指挥官 HUD 逻辑接入与批量小兵血条 — 技术方案](../DevelopmentDocumentation/20260829-指挥官HUD逻辑接入与批量小兵血条.md) | assets, commander, network, ui | 9/9 (100%) | — | 2026-08-31 |
| [飞船与场景模型尺寸归一 — 技术方案](../DevelopmentDocumentation/20260827-飞船与场景模型尺寸归一.md) | assets, network, ship | 9/9 (100%) | — | 2026-08-27 |
