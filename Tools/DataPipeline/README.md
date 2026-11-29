# GuLiStrike Excel 数据维护

## 巡天防空炮

在 `data/Excel/GuLiStrikeShip.xlsx` 的 `Parts` 表编辑 `SC_CIWS` 和 `SC_Single_Barrel_Turret`。每门炮的 `AirFireRateHz` 为每秒发数，每 1.5 秒一发填 `0.6666666666666666`。`AirShotDamage` 为单发伤害。`AirTracerLengthScale` 和 `AirTracerWidthScale` 分别乘在僚机对空弹的长度和弹芯宽度上。

运行 `python Tools/DataPipeline/export_data_from_excel.py` 后，在主原型地图通过 `Scripts/import_data_to_engine.py` 定向导入 `DT_GuLiStrikeShip_Parts`。导入器核对正式部件表与三份对局清单，伤害变更时重新导出并验证 200、600 和 NoSurvivors 的命中规则。新对局按地图配置的巡天部件表读取弹体尺寸。

## 僚机飞行性能

在 `data/Excel/GuLiStrikeShip.xlsx` 的 `WingmanFlight` 表编辑 `DefaultWingman`。三个字段分别是最大速度（m/s）、最大转向率（°/s）和机体表面安全余量（m）。默认值为 48、120、10。编队在构造运行配置时将米换算成厘米，攻击动作速度应在编队许可的速度范围内。

运行 `python Tools/DataPipeline/export_data_from_excel.py`，再通过项目编辑器执行 `Scripts/import_data_to_engine.py`。只导入本表时使用 `GULI_TABLE_FILTER = ["DT_GuLiStrikeShip_WingmanFlight"]`。导入报告列出每个编队实际解析的数值。修改正式性能后重新导出并校验 200 和 600 两档 Hybrid 清单。

## 肉鸽卡牌美术资源

`data/Excel/GuLiStrikeCardArtwork.xlsx`集中管理牌面、三种材质模板、六层参数与贴图绑定。
玩法表`GuLiStrikeRogueCards.xlsx / Cards`填写整数`ArtworkId`，导出器解析为原有`FrontMaterial`；原生卡表与运行时加载接口保持不变。折射子弹目前仅登记美术，不加入玩法卡池。

```powershell
python Tools/DataPipeline/export_data_from_excel.py --validate-only
python Tools/DataPipeline/export_data_from_excel.py
python Scripts/Cards/card_artwork_pipeline.py preflight
python Scripts/Cards/card_artwork_pipeline.py deploy
python Scripts/Cards/card_artwork_pipeline.py review --ids 6
```

新增结构先取得原生编译许可并加载；日常参数变化无需重编译。四张目录DataTable位于`/Game/GuLiStrike/Data`，是Excel生成物。目录导入原位更新对象，牌面按id应用并保存回读；已有纹理缺失历史源图时复用并报告，需要重导入时必须补齐源文件。忘记导出、活动PIE或目标资源有未保存内容时拒绝应用。

完整字段、初始id、兼容入口及评审方法见[卡牌美术目录](../../.agents/skills/guli-rogue-card-production/references/artwork-data-pipeline.md)。旧单卡写入脚本已退役或委托统一入口，勿用一次性初始化器覆盖日常源表。

次级单位（非玩家直接操控单位）的武器参数统一维护在
[`Data/Excel/GuLiStrikeSecondaryWeapons.xlsx`](../../Data/Excel/GuLiStrikeSecondaryWeapons.xlsx)。

| 工作表 | 维护内容 |
|---|---|
| `UnitSkills` | 指挥官兵种与武器槽关联、基础伤害、每秒发数、射程 |
| `Skills` | 技能执行方式、标签和“产生的法术场”（引用 Fields.id） |
| `WeaponMounts` | 兵种模型局部空间的枪口及瞄准点，厘米 |
| `WingmanWeapons` | 对空机枪、对地轰炸、基础自动枪、齐射导弹；武器资产、伤害、冷却、射程、弹速及攻击参数 |
| `WingmanTargeting` | 僚机索敌和释放半径、归队门槛、扫描间隔 |
| `Projectiles` | WM01实体导弹资产、兵种/槽/技能绑定及飞行、转向、碰撞、寿命参数 |

地面兵种ID仍在 `GuLiStrikeCommander.xlsx / Soldiers`；飞船及部件参数仍在
`GuLiStrikeShip.xlsx`。所有法术场/AOE的伤害、半径和时序统一在
`GuLiStrikeSpellFields.xlsx / Fields`，包括武器爆炸和传送；次级武器工作簿不再保留 `WeaponFields`。
枪火、尾焰、爆炸样式等纯美术表现继续由其美术DataAsset/Niagara维护。

## 日常修改

### 指挥官 StateTree

`GuLiStrikeCommander.xlsx / Soldiers` 的必填 `StateTreeAsset`（softobject）绑定单位行为树，使用完整 `/Game/Path/Asset.Asset` 路径：

| 兵种 ID | 树资产 | 自动行为 |
|---|---|---|
| 1、2 | `/Game/GuLiStrike/Commander/Behavior/ST_CommanderMass.ST_CommanderMass` | 据点推进，出生授予一次 |
| 3 | `/Game/GuLiStrike/Commander/Behavior/ST_CommanderMiner.ST_CommanderMiner` | 持续采矿 |
| 4 | `/Game/GuLiStrike/Commander/Behavior/ST_CommanderBuilder.ST_CommanderBuilder` | 持续建造 |

能力名称、自动激活及生命周期维护在树的 Commander Actor／Mass Schema 配置中。每个单位有独立树实例和任务队列；停止、消费记录与工作进度不回写资产。服务器按原有 10Hz 任务节拍执行树，客户端只查询配置和接收原有摘要。

1. 修改 Excel 后运行 `python Tools/DataPipeline/export_data_from_excel.py`；导出校验软引用格式，运行时再验证资产已编译、Schema 与兵种匹配。
2. 增加反射类型或改变表结构时，按项目流程先取得编译许可，再构建 `GuLiStrikeEditor Win64 Development`。
3. 现有三棵树通过 `python Scripts/ue_exec.py Scripts/inspect_commander_state_trees.py` 读回。旧资产需要执行 V2 层级迁移时使用 `Scripts/migrate_commander_state_trees_v2.py`。
4. 脚本最后检查旧任务 DataTable 的引用并删除；有残余引用时明确失败，不强制清空引用。记录位于 `Artifacts/CommanderStateTree/`。

旧特殊任务源表、目录、执行器和专用导入脚本已退役。通用任务设置保留；命令中的 `Special`、`SpecialTaskId` 和 1／2／3 编号作为网络兼容字段保留。运行中不热换树。实施与交付边界见[StateTree 迁移记录](../../Progress/DevelopmentDocumentation/20260921-指挥官部队StateTree接入与特殊任务退役.md)。

前三行是列名、类型、必要性元数据，第4行开始填数值。`id` 是稳定数字ID，`name` 是稳定UE行名，两者不要因显示文本变化而改写。
距离默认使用厘米，弹速用厘米/秒，`AttackRatePerSecond` 是每秒发数，`CooldownSeconds` 是秒/发。
### 单位圆形避障与尺寸

`GuLiStrikeAvoidance.xlsx` 是避障参数唯一源表，沿用三行元数据。`Units` 覆盖 6 个兵种，`BuildingCircles` 维护建筑的圆及施工阶段，`OreClustering` 维护矿簇合并限制；`_说明` 为中文说明，不导出。

`RadiusMeters` 控制实际碰撞圆，净距默认 0，接触余量 2 厘米；半径不再量化为 3 米格。`GridReferenceDiameterMeters` 独立维持原模型大小与占格尺寸，改半径不会缩放模型。旧 `Soldiers` 的 `MassAvoidanceRadiusMeters`、`MinAvoidanceDistanceMeters` 已删除，`ModelWidthMeters` 不再作为避障半径来源。

修改后运行 `python Tools/DataPipeline/export_data_from_excel.py`。停止PIE、打开 `/Game/Maps/LVL_CommanderMassPrototype`，再用 `python Scripts/commander_editor_python.py --file Scripts/import_avoidance_data.py --timeout 90` 导入 Soldiers 与三张圆形表，并自动重导、校验正式200/600兵Hybrid清单。新增或改变反射字段时，先编译并重启源码版编辑器；单纯数值修改不需编译。参数在新对局加载并加入 Hybrid 配置校验，运行中的单位不逐帧查表。专用网络验收变体需更新时，另执行 `Scripts/Network/migrate_avoidance_acceptance.py`，不将测试变体写入正式Excel。

默认每秒 10 个移动步，使用 Demo 原主动绕侧：受阻时左右分别按 `TurnAngle1Degrees` 至 `TurnAngle7Degrees`（20/37/55/73/91/111/134度）找到第一个可行方向，再比较两侧。代价为转角弧度减去可走距离/半径乘 `ClearancePreference`（0.0425），沿用记忆侧再减 `SidePreferenceRadians`（0.38）。接触后保留一次切线滑动。旧初始外偏、换边增角、最大额外角和重试字段已删除。

角度正余弦在单位目录加载时缓存；每次扫圆只查沿途空间格，移动复用选中方向的前探命中。单位移动后立即更新圆位置，覆盖格没变时不重建桶成员。畅通时1次、最坏16次扫圆，最多14次为侧向采样。选择与滑动合成的位移经一次NavMesh表面约束后应用。普通集结在目标区域内短暂无进展后就地落位，工程工作点保持精确。实际地形导航失败继续使用原导航恢复。

### 武器表导入

`Skills` 和 `WingmanWeapons` 的“产生的法术场”列为 `int / Optional`，填写 `Fields.id`。
WM01导弹目前填 `1`，僚机对地导弹填 `2`；机枪等没有法术场引用的攻击留空或填0。
导弹发射与对地轰炸必须填写有效的Combat法术场ID；不存在的ID、类型错误或重复维护会在导出时拒绝。

1. 在武器表修改武器参数或法术场ID；在法术场表修改AOE参数，保存并关闭文件。
2. 在项目根目录运行 `python Tools/DataPipeline/export_data_from_excel.py`。
3. 停止PIE，运行 `python Scripts/ue_exec.py Scripts/import_secondary_weapon_data.py`。
4. 导入脚本先导入统一Fields，再导入武器表。检查 `TestResults/SecondaryWeapons/import-report.json` 的 `passed` 和逐行原生回读。
5. 下一次开始游戏时使用新快照；进行中的战斗/已发射弹体保留其原有冻结配置。

只有新增列、改变类型或增加工作表时需要在第2和第3步之间重新编译 `GuLiStrikeEditor`。
JSON、CSV、DataTable是生成物，不作为日常数值维护入口。

## 伤害与弹道规则

- 在 `Skills` 中填写了“产生的法术场”的武器，其 `UnitSkills/Damage` 必须为0；实际伤害在 `GuLiStrikeSpellFields.xlsx / Fields` 中维护。
- 僚机对地轰炸的 `Damage` 留空，使用“产生的法术场”所引用的全局法术场数值。
- 普通地面机枪与僚机 `WingmanMachineGun` 都是即时命中；对空弹速字段目前不造成伤害飞行延迟。
- 僚机 `WingmanBasicAuto`、`WingmanMissileSalvo` 的 `AttackPattern=Legacy` 表示保留既有武器执行链。它们也从此工作簿读取参数，不再依赖资产中的内联数值。
- WM01的 `MotionProfileRow` 由导入脚本自动绑定；发射时用原生解析器读取并冻结 `Projectiles` 行。配置无效时不会静默退回资产数值。

## 序列化兼容与全局法术场

迁移保留已有 DataTable 资产名和 USTRUCT 名。以 `DT_GuLiStrikeCommander_UnitSkills` 为例，其真实来源现在是
`GuLiStrikeSecondaryWeapons.xlsx / UnitSkills`，以 `Data/Json/manifest.json` 的 `sources` 为准。
旧名字仅表示序列化身份。

所有法术场只有 `GuLiStrikeSpellFields.xlsx / Fields` 一个维护入口，manifest也只记录这一来源。
导出器将“产生的法术场”的数字ID解析为该行的 `name`，写入既有运行时 `EffectConfigId` 字段；
这只是自动生成的兼容引用，无需在Excel同时维护两列。
武器上下文的引用优先于特效资产的默认ConfigId，因此改武器引用后，伤害、半径和时序按所选法术场解析，
美术资产继续提供表现。未提供武器引用的直接调用仍使用资产默认法术场。
所有工作簿通过校验后才写生成物，校验失败不更新JSON、头文件或manifest。

僚机武器数值随正式 Excel 导出器更新。
历史的 `migrate_unit_and_spell_field_tables.py` 在新工作簿存在时会退出，避免重新创建旧维护入口。
历史的 `migrate_secondary_weapon_tables.py` 识别统一法术场版本后会退出，避免再次拆出 `WeaponFields`。
本次归并脚本为 `Scripts/consolidate_spell_field_source.py`，完成后重复运行不覆写数值。

## Ground 机动与表现配置（2026-10-24）

`Data/Excel/GuLiStrikeMech.xlsx` 新增 `Mobility`、`Gait`、`GroundIK`、`Camera`，沿用 JSON/CSV、自动生成行结构和 DataTable 流程；技能表继续维护喷气、燃料与空中移动。生成物不作为调数入口。

修改源表后运行 `python Tools/DataPipeline/export_data_from_excel.py`。停止PIE，在 `/Game/Maps/LVL_CommanderMassPrototype` 执行 `python Scripts/commander_editor_python.py --file Scripts/GroundMech/MechaDestroyer/import_mobility_tables.py --timeout 50`。定向入口调用标准导入器并逐字段回读，随后更新混合空间、BP相机默认值和200/600网络清单；支撑曲线容差改变时自动重新派生曲线。其他地图会在导入前拒绝，避免导出错误场景的网络清单。

出生时冻结配置快照，重新进入游戏后生效；普通数值导入不编译C++，不重建动画图。新增字段需要导出并编译后再导入。首次安装图使用 `install_ground_mobility.py`，日常导入不调用。动画更换后可用 `bake_ground_contacts.py` 读取原始轨道和真实脚底生成标定报告，再用 `author_mobility_tables.py --calibration <报告路径>` 把派生标定数值写回Excel并重新导出；不维护第二份独立数值源。

详细字段、基准、运行版本和验证边界见[Ground机动交付](../../ArtSource/Characters/GroundMech_MechaDestroyer_20261023/Production_A4_B_v2/UE_Export/GROUND_MOBILITY_DELIVERY.md)。

## 游戏文本（2026-09-20）

肉鸽卡牌的文案和高亮均维护于Excel：`GuLiStrikeGameTexts.xlsx/Texts`保存说明及`Unit`/`Gain`标签；`GuLiStrikeRogueCardUI.xlsx/TextStyles`保存字体、字号、字重、sRGB颜色与描边。项目导出器生成JSON和原生行类型后，在空闲UE运行`Scripts/Cards/apply_single_line_card_text.py`，原地填充公共文本与样式数据表、重建StringTable并派生UMG样式表。脚本不固定样式值；首次新增类型需要编译，后续只改样式值无需重编译。当前说明单行、黄色加粗，不显示叠加/获取次数解释；校验与结果见[单行文案记录](../../Progress/DevelopmentDocumentation/20260929-肉鸽卡牌单行文案与高亮.md)。

`Data/Excel/GuLiStrikeGameTexts.xlsx / Texts` 是本轮指挥官界面文案唯一编辑源。为直接满足文本维护需求，这张表采用三列特例，不要求其他表的 id/name/Note：

| 行 | A | B | C |
|---|---|---|---|
| 1 | 文本id | 介绍 | 内容 |
| 2 | str | str | str |
| 3 | Necessary | Necessary | Necessary |

文本id 为稳定英文标识（支持点、下划线），导出为 Name/TextId；介绍说明用途，内容为实际显示文案，可含换行和 `{0}`、`{1}` 等运行数据占位符。不得修改已引用 ID 或删除所需占位符。导出校验空值、元数据、大小写重复 ID 及 C++ 引用缺失。原有表规则不变。

导出仍运行 `python Tools/DataPipeline/export_data_from_excel.py`；结构变化后编译，再在 UE Python 执行 `Scripts/import_game_texts.py`。导入逐字段回读并保存 `DT_GuLiStrikeGameTexts_Texts`。运行时 `GuLiGameText` 只读加载 DataTable，FText 处理参数，缺失项显示 ID 并报告错误。数字格式、标识与兵种／建筑已有名称仍由各自事实源负责，不复制进第二份配置。


## 特效目录（2026-09-21）

`Data/Excel/GuLiStrikeVfx.xlsx / Effects` 统一维护视觉资源与三轴基础缩放。资源路径和缩放相同必须合并 ID，用途描述不参与去重。其他源表只存整数 `…VfxId`，可选为 0；必需字段拒绝 0。导出前校验目录、跨表和 INI 引用，错误时不写任何生成物，并生成 `GuLiVfxIds.h` 供 C++ 使用。

导入使用 `Scripts/Vfx/import_vfx_tables.py`，目录资源为真正软引用，DataTable 所在目录已纳入 Cook。完整 API、ID 维护、异步加载、缩放与蓝图说明见 [特效目录维护](../../Scripts/Vfx/README.md)。
