# SG3 / 555

The opt-in [combined city/building/figure timeline](SAV_FIGURES.md#combined-n200-and-annual-messages-2026-10-22) extends N100→N200 for **6/6 original pools** with explicit farmer time1000 and CRT state1. N200 installs335/335 outcomes:192 originals plus143 allocation events,161 placed figures,176/176 decoded primary/cargo components and166/166 consistent nonzero primaries. It completes1,065/1,065 original building outcomes,25 created ruins,one destroyed original,52/53 original animation candidates and55 image reselections. New emigrant,MusicSchool,Mill/Warehouse,Hunter dispatch and annual-message continuations retain existing image selectors and atomic installation. The new annual response-mode2 caller premise has no library default. Without farmer time,source2 refuses update32; without CRT,source4 refuses85 and source2 refuses178. All four input modes and per-N before→after tables are in SAV_FIGURES. Saved snapshot remains the default; original future-frame agreement is unmeasured.

New effect rendering loads startup slot17 `Destruction.sg3`. Debris kind0 uses `417CC0`,groups2201..2204 or220A,frame counter+5 divided by explicit speed+61;flame type2 uses `4CE000`,groups2205..2209 and its separate byte+41 advanced through `5CFE60`. Runtime animation+16C is required metadata from the public disaster service,independent of serialized ambient+17C. The kind-dependent view0 draw-cell shift is229 except kinds4/18;flags2 do not suppress it. Created type161 ruins use the existing terrain612 selector with random&7 and decode through `China_Terrain`. SG3 parsing and decoding are unchanged.

The [SAV19 figure consumer](SAV_FIGURES.md) binds saved image words through startup slots14/38/39/40 (`SprAmbient`/`SprMain`/`SprMain2`/`SprMain3`). Those version214 archives have no system prefix,so physical ID is low14+1,unlike the version213 surface's low14+201. Selected sprite offsets34/36 anchor figures,including mirrored payloads. Saved playback remains the default and decodes174/174 component images. The forward selector matches158/158 visible nonzero primary words (before115/158),with20/20 cited live-type branches (type1 limited to inline effect kind13) and0 remaining nonzero misses;hidden nonzero figures match6/6 separately. Cargo selection independently matches16/16 nonzero secondary words and158/158 including absent cargo;forward mode decodes174/174 components. Both selectors and their linked-figure context contain no saved image words. `0x408170`/loader`0x5CD51B..524` resolve group code through lookup physicalID−1;`0x5CFDF0` uses frame-major interleaved directions,SG+30 frame count and SG+32 direction count,clamping frame/direction before arithmetic. Direct per-type updaters can instead use literal stride8 or linear counters,as documented in SAV_FIGURES. Cargo groups use resource,cart style and amount bands from saved state. SG3 parsing/decoding is unchanged.

Zero-image load outcomes are now **28/28 resolved as invisible until an admitted update**,not28 additional placements. Postload`0x534D13→0x4D6C40(1)` uses the separate callback table`0x84E788+40*type`;both types1/76 reach`0x4D6CF0`,which clears primary/secondary words. The scheduler can run updates before first draw,so158/192 remains a saved-snapshot playback score,not measured first-frame fidelity. Kind13 is a fish/water ambient effect:selector`0x4181B1..209` uses **code1C0F,archive14/group15,`SprAmbient.sg3`,physical490,24 frames×1 direction**. Its first-tick diagnostic increments saved u8 counter,wraps at3×SGframes,and selects base+counter/3;all7/7 predictions decode without entering the scene. Pheasant action19 changes state before image selection;21/21 first-tick predictions remain explicitly blocked. Original executable hash and full call-order evidence are in SAV_FIGURES. Nonzero scene timing remains refused;this does not generalize explicit asset sequence previews to original animation.

The [N300/N500/N1000 figure extension and audio audit](SAV_FIGURES.md#n300-n500-and-n1000-with-audio-enabled-2026-10-21) extends the shared complete measured horizonN200→N1000 with explicit CRT state1:6/6 pools,203/203 outcomes,82 placed figures,90/90 decoded components,82/82 consistent primaries,53/53 building frames and21 reselections. Six original-data prey deaths and six collections are reached. Mill delivery, trader/crew removal, empty-house arrival, Watchtower return and failed-route recovery carry their cited continuations. House conversion and storage changes rerun existing building selectors and install bindings/surface cells atomically. Explicit sound enabled/disabled have identical reached simulation results; projectile allocation still consumes CRT once per successful allocation. Both inputs remain absent by default, and the App also leaves the new edit-mode input absent. Without CRT,N1000 completes3/6 pools and49/192 outcomes; refused pools install no prefix. Individual first-update208/208 components, ordered first-update207/207 components and k1 scene274/274 overlays remain covered. SG3 parsing/decoding and saved playback158/192 remain unchanged; original future-screen agreement is unmeasured.

公开来源：[SG 格式](https://github.com/bvschaik/citybuilding-tools/wiki/SG-file-format)、[MIT sgreader](https://github.com/bvschaik/citybuilding-tools/tree/ea749c6e8bfa14ccb2ce5f1565b8f0501124a053/sgreader)；许可见根目录 THIRD_PARTY_NOTICES.md。实现是现代数据解析器，不使用原版代码。

索引起点 40680 = 80 字节头 + 600 字节索引 + 200×200 字节保留 bitmap 表。213/214 的图像记录分别为64/72字节；跳过 dummy ID0，保留其后使用中的逻辑 ID，包括镜像引用。头部容量槽位与使用中的计数分别读取，STATUS 分母用后者。

公开的 [Index 字段](https://github.com/bvschaik/citybuilding-tools/wiki/SG-file-format#index) 位于80，含300个 uint16 LE 图像ID。原生解析器现保留在 `SG3Archive::imageIndex`；`sg3LogicalIndexForGroup` 只作包内数字查找，返回排除dummy后的零基数组索引，拒绝ID0、越界slot、超过使用计数及不一致数组。容量范围不代表有效ID。真实58/58包的17,400个slot中，1,783个非零引用全部有效；当前Release/UBSan各61项自造检查通过。公开文档的市场slot示例来自Caesar3；Emperor的类别含义、MAP字段到slot的关系及选包规则仍未验证，不能套用。

尺寸在20/22，类型与压缩标志合读为 uint16（50）；bitmap ID在56。此前 `originX/Y` 名称误导：公开表将34/36明确命名为**动画图像X/Y偏移**，不是静态MAP绘制origin。原生结构现改为 `animationOffsetX/Y`。本地更早证据还曾把24/26误标为origin；该字节位置错误已修正并重验，像素计数和矩阵不变。40个已匹配水面ID及4个树模板的34/36字段均为(0,0)，只保留原值，不作为静态锚点证据；24/26未在本审计中解释或用于配准。支持原始555、透明RLE、78×40 Emperor diamond、向前已有记录的负相对镜像，以及214 alpha。外部文件按 bitmap 名称定位并修正一字节偏移；禁止逃出所选目录。等距尺寸由78×40合同确定，避免58×30的120像素歧义。

78×40是单格 **base** 尺寸，并非所有单格记录的整幅画布尺寸。复用9条已匹配地面正样本，宽均为78，高46×2／49×7，均含3200字节base与额外RLE top；故严格78×40整图池遗漏9/9。当前现代解码与旧导出9/9一致，按画布底部base中心放置恢复10/10旧画面匹配；整幅画布中心放置0/10。这核验了解码几何与比较方法，不给出原版MAP静态origin。分离base/top再透明覆盖重组9/9等于整图，这9条的base/top像素无重叠且非透明alpha均255，未证多记录合成或分数alpha混合。尺寸、2×换算、窗口裁剪与正对照门禁详见 [MAP正对照](MAP.md#positive-control-gate-for-the-finite-canvas-negative)。

新增 `sg3SingleCellGeometry` 仅识别有效逻辑记录／负相对镜像源的type30、宽78、高≥40、uncompressedLength3200、tileSize0/1；返回源画布尺寸和底部base几何中心，不读取动画偏移作为静态origin。`renderSG3SingleCellCanvas` 接受调用者中心，在透明、有预算限制的视口复制整幅解码画布，使用最近邻、明确越界裁剪，不作MAP选图。原生浏览器可手动输入逻辑ID并选择单格基底对照；未证的选图和原版锚点在界面保留未知。Release/UBSan各78/78自造检查通过；实际2,983/2,983候选均生成画布及CGImage。旧正对照9/9纳入、10/10完整匹配，重新固定比较的16格仍0/16。首次原生窗口展示1/1，但屏幕5位掩码比较225/8,224像素不一致、8位最大误差1，尚未通过；不能把呈现差异报作解码失败或完整场景成功。 独审已确认实际producer buffer→CGImage provider全字节一致，差异发生在之后；一次自造显示对照的provider16,384/16,384像素精确，AppKit缓存65,536/65,536像素保留2×重复，默认／显式BGRA截图一致，四个内部色阶区域缓存→截图最大误差均1。不会修改源色或放宽阈值追求屏幕0；解码精确度和严格屏幕差异分开报告。详见[高画布限定结果](MAP.md#declared-tall-canvas-pool-and-fixed-sixteen-cell-result)。

公开多格base以行序拼接单格diamond；通用比较助手新增 `isometric_subbase_centres`，仅按宽80n−2、高≥40n推导源图中的n²个基底中心，要求调用者另证type30与n²×3200字节。它不定义MAP锚点、不选素材、不做任意像素偏移搜索。自造比较检查现46/46；真实元数据支持2..6格边长布局。本轮只解码20条数据标签land1/land2的2×2画布，四个公开子格位置对齐两处合计160次，完整画布／完整子基底均0；一个同视口无道路四邻格的新单格对照则有1个唯一完整内容匹配。详见[道路邻接对照与有界多格假设](MAP.md#same-view-clear-ground-control-and-bounded-multibase-hypothesis)；未知选图和原版放置规则保留。

本地58个索引中两份旧头值74480由公开兼容规则接受。9,059条mask均在颜色流后按RLE完整消费；把alpha字段当绝对文件偏移有7,918条不满足合同。保留该元数据，不猜测其原版内存意义。输出为预乘BGRA；F81F只用于旧原始type0色键，压缩字面保留（[公开问题9](https://github.com/bvschaik/citybuilding-tools/issues/9)）。

运行 `make sg3-test` 和 `EMPEROR_GAMEDATA_ROOT=/absolute/GameData make data-metrics`。未设置变量正常SKIP，真实资产只读；只输出汇总数字，不导出图像或dump。窗口动态列出全部SG3，按逻辑ID原生显示；失败清空旧图。

指标记录在 STATUS.md：解码/CGImage成功、缺依赖及当前校验拒绝分别计数。透明fallback不算成功。像素与原版显示逐图一致性未测；完整场景、动画、地图语义及游戏逻辑未由此证明。

Anyang 原版截图的离线核验现有**78处水面图块位置 /40个基础内容候选ID（不是已确认的原版实际选用ID）**，在同一1,478个78×40 type30候选池内，78/78均有唯一5位RGB掩码匹配。它们含**374,400个逻辑RGB项**、**1,497,600个物理RGB项**；后者包括2倍缩放的四倍重复，不是更多独立内容。此前8块对应38,400逻辑项和153,600物理项。原始8位色仍有RMSE2.814–2.899、最大误差6，未修改解码颜色合同。同水域ROI的参考位置覆盖从22.94%增至53.15%；这仍只证明源图像内容出现在截图位置，不证明MAP字段、选包、变体/动画或全城绘制。相对格子间距已测量，水域证据的14个条件候选基线及后续条件地标重放、非盲测和未证锚点范围见MAP；岸线像素一致性仍未验证。详见 [配准和比较限制](MAP.md#offline-anyang-registration-and-sg3-visual-samples)。派生像素及坐标记录只保存在本地。

零尺寸、零载荷的逻辑记录单独返回 `EmptyRecord`，包括镜像指向同类记录；保留ID，不生成透明替代图，不计解码成功。真实数据全部427条符合此精确形状。该判断在依赖解析之前进行，避免把空记录误报成缺像素文件。此前418条未分类拒绝及9条先被缺文件遮蔽的记录已归此类；非空记录71,943条中192条缺同一个companion，其余全部通过，当前未发现有效记录的解码拒绝或未支持类型。分母与原版视觉一致性边界保持不变。

## Shadows under moving figures

DATA1024 has both literal-copy and shadow-aware RLE drawing paths. At
41B0C8 and 41BE3C the latter passes a source word and the current destination
to 41AEC0. For source word `0x7c00`, 41AEE0 halves the RGB555 destination
channels. The comparison uses the full word. A high-bit `0xfc00` has the
same expanded red color but fails this comparison.

`HYPOTHESIS(figure-shadow-marker)` selects that path for alpha-less type 256
figures in SprAmbient and SprMain, SprMain2 and SprMain3. It represents a
shadow as premultiplied black with alpha 128 before mirroring, scaling or
downsampling. This halves expanded 8-bit destination channels and keeps the
CPU renderer and deferred draw list on the same source pixels. Truncation
in the original 5-bit channels can produce slightly darker pixels. The
ordinary decoder and sequence preview, buildings, interface and destruction
artwork keep their source colors. The cache separates the two interpretations.

To verify the remaining assumptions, compare a matching original walker
over light and dark surfaces at 1×, including a mirrored frame, a cart and
an overlap. Check which draw calls select 41AEC0 and whether a shadow alone
can be clicked. The native picker currently includes the nonzero shadow alpha.

The native `walker-turn-test` independently reads the RLE words for its
expected images. Six installed saves cover 44 frames, 436 commands including
211 mirrors, and 28 mixed frames. The authored scene also checks an adjacent
high-bit red, a near-red body, a transparent gap and a marker over a blue
roof in both depth orders at 1× and 2×. These tests cover the native rule.
The separate cache test accepts `--source` for a compatible empty city if
the older isolated save is unavailable. The local comparison uses
`Save/zoom/历史战役自动保存_1.sav`.

## Missing ChinaMapProj resource and empty-record closure

2026-10-14对两个获准目录做只读依赖核对，目录可用性检查基线 **0/2→2/2**：用户GameData检查74,163个常规文件路径，原应用bundle在只跟随目录内符号链接的条件下检查15,471个路径。两者都没有名为 `ChinaMapProj.555` 的文件、大小写变体或同名符号链接；只存在 `ChinaMapProj.sg3`（bundle还含一份旧副本的索引）。没有在这两个目录外搜索。应用中的22个向外链接及55个坏链接未跟随；这明确限定了目录内缺失结论，不扩展为全机缺失。当前缺依赖不是已证实的大小写或相对路径解析故障，故不改查找规则、不跨根fallback、不复制或生成资源。

分别以当前GameData和原应用实际游戏根调用同一原生metrics程序，**2/2**完整汇总一致（仅耗时不同）：58/58索引、72,370逻辑记录，解码及CGImage **71,751/72,370**，空记录427、缺依赖192、无效record/payload和unsupported各0。非空分母为71,943，解码 **71,751/71,943 (99.73%)**；这是另外注明的分类分母，不替换72,370总逻辑ID分母，也不将空记录报成解码成功。新增解码进展 **0**。

独立仅索引字节审计与原生分类逐类一致：**427/427**逻辑空记录经合法负镜像解析后均为width=height=length=0，源alphaLength也均0；包含388个空源记录和39个镜像逻辑记录。它们保留ID且依赖检查之前返回 `EmptyRecord`，不是像素解码失败，不创建透明代替图。`DATA/ChinaMapProj.sg3`的201条记录单独通过原生分类复核 **2/2根**：空9、非空缺依赖192、解码0、其他拒绝0。192条都是非镜像、内部像素记录，按已支持格式依赖同名 `.555`；其原版用途或生成机制仍未测，不猜测替代像素。

当前应用的实际可选数据根是 `/Applications/皇帝龙之崛起.app/Contents/Resources/drive_c/EmperorRotMK[ZeaS]`，若用户希望改用它，必须显式传入 `--data-root`；它在此验证中也缺该文件，**不是已找到的完整替代根**，不能提升这192条覆盖。当前用户根保持 `<user-supplied-data-root>`，所有真实验证仅对相应子测试进程设置 `EMPEROR_GAMEDATA_ROOT`，不修改全局环境、不把两份数据合并。

既有自造SG3测试Release/UBSan各 **78/78**通过，包含真实缺依赖、路径逃逸拒绝、空源及空镜像、带载荷零尺寸无效记录。metrics包装器与原生程序在未设/空根下各 **2/2 SKIP**。解码器行为无需变更；本次提交仅保存汇总和已确认缺资源阻塞，全部原文件保持只读，原版界面无操作。

原生消费者按枚举数组的实际长度检查选择索引，不保留旧固定六包上限。真实窗口逐个打开58/58个索引，总计72,370个逻辑ID；首记录57个实际显示、1个明确缺依赖。空记录及缺依赖均清空旧画面，空记录在缺像素文件的包内也不被误报成依赖失败。

## 水面时间关系与动画元数据边界

一次已批准原版实例的暂停／恢复观察已由独审复核：两组暂停重复帧完全一致，恢复再暂停后78/78固定水面位置变化，树冠对照不变，详见[原版时间观察](MAP.md#controlled-original-pauseresume-observation)。这是水面内容随运行变化的证据，不能自动等同于选用了某条SG3动画帧链。

公开 [Images 表](https://github.com/bvschaik/citybuilding-tools/wiki/SG-file-format#images) 已命名以下字段；此前“文档未定义动画字段”的概括不准确。现代MIT SGReader跳过这些动画字段，静态解码成功不等于动画语义已证。

| 记录内偏移 | 类型 | 原生保留字段 / 公开名称 |
|---|---|---|
| +30 | uint16 LE | `animationSpriteCount` / animation sprite count |
| +34 / +36 | int16 LE | `animationOffsetX/Y` / animation sprite X/Y offsets |
| +48 | uint8 | `animationReversible` / animation reversible flag |
| +58 | uint8 | `animationSpeedId` / animation speed ID |

五个值原样保留，不把标志规范化为bool、不拒绝未解释的count或speed ID，也不把动画偏移应用为静态origin。Release/UBSan分别通过**61/61**自造检查，包括213/214、LE最大count、正负偏移端点、原始byte值、dummy排除与静态解码不变。独立读取SG索引字节的真实汇总检查覆盖**58/58包、72,370/72,370逻辑记录、361,850/361,850字段**；此前完整五字段保留为0/72,370。解码/CGImage仍为71,751/72,370。未设置／空`EMPEROR_GAMEDATA_ROOT`仍成功SKIP；未导出逐记录字段或像素。

只读检查中的一个查表起点至下一更大起点区间仍只是**72条有限数值记录**；72/72均为78×40、type30、uncompressedLength3200、动画偏移(0,0)。该范围不赋予Emperor槽类别或帧链含义。共享表提供字段名，但没有闭合Emperor的帧序、count是否含base、方向分组、可反转端点重复或speed ID到实际时间的合同。特定剩余字节全零也不等于禁用动画。当前缺口应称为**有字段名、消费语义未闭合**；没有闭合原版播放规则；下文的明确ID资产预览不推断该规则。

首先冻结72长度各因数对应的**12种连续分块＋统一相位**假设及原58/20位置划分；**0/12**通过。之后另行记录三种探索性解释：前48项按奇偶交错成两个24项序列加后24项共享相位；48项与24项分组且模差为2:1；以及两组独立模差。三者在两张受控后续帧和四张此前未做内容解码的旧截图上均一致，每一比较均为58/58训练、20/20留出；四张旧图各78/78池内唯一匹配。留出集合被复用，所有截图先于新协议存在，故这是**回顾性有限重放，不是新的独立盲测**。交错解释的三类位置数为33/22/23，在已测时间状态间保持；受控后续模差为20/21，48项解释相应为40/42。三种解释未被区分，不能据此确定帧序、帧率、引擎实际ID、随机性、MAP基础选图或长期周期，更不能把候选公式接入渲染器。

另固定两种颜色重标记键：原RGB5、上述数值类别加原RGB5，目标为后续RGB5。均有训练反例。较细的类别＋颜色键，在再暂停帧有**381/513**训练键歧义，任何单值映射至少错**66,433/92,800**个训练逻辑像素；32,000个留出像素中134个来自训练单值键，其中47个不一致，31,852个键已歧义，14个未见，后两类不算通过。源图训练原始RGB和RGB5各300个键，全体各308个，观察集合中的键划分相同，因此反例并非仅由5位量化合并造成。这只排除所测“观察到的颜色／类别决定新颜色”单值映射；**隐藏调色索引、分层或位置相关着色等机制仍未排除**，也没有证明必须由换SG记录实现。设置及捕获颜色配置未变，不代表水面专属调色机制未变。

上述数值水面关系分析离线使用已有截图和只读SG3数据；后续原版四格足迹观察单独记录在MAP，未新增启动、安装或上传。字段保留验证只读索引并输出汇总。72条范围、详细内容ID、协议、候选及颜色记录留在本地；Git只保存汇总和限制。原版实例按授权继续保持暂停；MAP→SG3关联仍为0/167。


## 冻结失败格的有限 base 内容识别

本次从固定3×3中先按几何检查五个失败点：**0/5** 的完整base不受当前候选RLE覆盖，故不从其中裁掉坏像素。改用此前已经冻结、原截图中可见无遮挡的(65,33)，原物理中心(1118,336)；同视口阳性(66,43)，中心(398,776)，既有完整内容ID361。目标的完整public78×40 diamond有 **1,600逻辑/6,400物理像素**，当前候选RLE覆盖0且每像素只有一个base paint。这个当前候选支持审计不证明原版没有额外层。位置继承已测的条件性道路格对应，不再次拟合坐标。

固定窗口、ROI、UI排除和RGB5精确标准均沿用；两点所有6,400物理base像素保留原始最近邻2×重复，四个物理采样均检查。Hash仅作加速筛选，命中后逐个RGB5三元组精确复核，不允许hash碰撞成为正例，也不设最少差异接受阈值。

| 冻结域 | 记录/来源范围 | 完整base变体数 | 目标命中 | 最少不同逻辑像素（诊断） |
|---|---|---:|---:|---:|
| 既有单格缓存 | 2,983记录，11个有候选档案；原58档案枚举域 | 5,966 | 0 | 501/1,600 |
| 声明的多格base子片 | 1,131记录，29个档案 | 26,612 | 0 | 1,578/1,600 |
| 自然78×40常规RLE、精确diamond alpha | 181元数据/解码记录中7个合法完整base，2个档案 | 7 | 0 | 1,600/1,600 |

旧2,983缓存全部复用，新增解码 **0**。两个变体是：完整现代解码记录的底部40行合成base；只保留声明uncompressedLength3200流的raw base。它们共享同一1,600掩码，不将忽略的RLE全图称作完整sprite成功。阳性仅匹配 `China_Terrain.sg3` ID361的这两个base变体，**1个逻辑记录/2变体**；这只是该有限域内的base内容，不是整个原资源唯一性。

多格域仅按有效源type30、宽80n−2、高≥40n、uncompressedLength3200n²、tileSize0/n及合法后向镜像定义，n2..6；不按文件名/颜色/ID挑选。记录数分别n2:410、n3:22、n4:676、n5:16、n6:7。公开isometric行序给出 **13,306个**固定源子基底位置，每个比较raw与完整记录合成两种版本；**26,612/26,612**变体完整不透明。旧20个2×2整图缓存复用，新增完整记录解码1,111、raw版本解码1,131，失败 **0/2,242**。新域在旧11个候选档案之外增加18个；大画布在原版中的整体锚点并未由子片比较证明。

另在58档案/72,370逻辑记录的元数据中，仅自然宽78、高40的已支持常规类型产生type256:180、type257:1，共 **181/181解码**，失败0。先冻结与参考颜色无关的合法几何条件：alpha必须在固定diamond的全部1,600像素为255，外部为0。7条满足；174条不满足，其中172条含部分alpha。这172条是完整不透明base域外的组合未知量，不是已经否定的透明层。没有将它们的未覆盖像素删除以宣称匹配。

合计 **32,585/32,585**合法完整base变体在冻结目标处精确核验，目标记录 **0匹配**；三阶段阴性与各候选数均保留。阳性门禁通过，未识别目标实际图，故没有把最接近记录当实际来源，也未回推MAP字段/bitmap关系或制造选图规则。边界包括：未测编码/画布几何、原版多记录合成、源alpha消费、色彩消费及未闭合的原版锚点语义；本结果不证明目标在全部原资源中不存在。完整城市关联仍 **0/167**。

可复跑 `scripts/base_content_audit.py --manifest /absolute/local/replay-manifest.json`：真实模式只由 `EMPEROR_GAMEDATA_ROOT`配置源资产根，显式私有manifest提供已验证的原生解码缓存、冻结参考和点位。根的缓存出处必须相同；它重用像素缓存，不重新生成资产、不输出像素/hash dump。单格、固定多格masked、常规alpha三种cache schema均保留数量和匹配元数据；原生导出记录/解码失败计数独立存于本地协议。未设/空根在无site-packages时也 **2/2 SKIP**。`make base-content-audit-test` **11/11** 自造检查覆盖完整mask、重复别名、单像素错误、hash碰撞复核、alpha未知、四物理样本、透明角、几何缓存、全框坐标/禁止负索引绕回、出处和SKIP；这些不计原数据进展。

下一项最直接的数据支持是一个另行冻结的透明层假设：已存在172条自然78×40部分alpha记录，完整base测试尚未覆盖其与固定MAP候选底图的组合。若测试，保持该底图、源alpha和位置不变，限定标准premultiplied source-over，并保留阴性；即便精确一致也只形成可验证组合来源假设，不证明原版使用该合同。当前不继续扩大完整base域，不改变阈值、alpha、位置或游戏逻辑。原版同实例保持打开，本次无原版输入/新截图；所有cache、源像素、局部协议与结果留在Git外。


## 固定底图的单层原始 alpha 对照

随后只核验上一节未纳入完整不透明base的172条部分alpha图。**172/172**来自version214 `DATA/destruction.sg3`，有效type256、bitmap索引0，其原始名称为 `dust_clouds_02`；都是内部像素源、自然画布78×40、独立alpha流非空。非零alpha支持33..1600像素，全部位于固定public diamond内，外部非零alpha0；13条覆盖完整diamond，其他为子集。非零alpha原值范围8..255。它们全部记录动画offset(41,28)，该字段不作为静态origin；16条animation count11、156条0，不推断帧链或时间规则。bitmap名称和尺寸不证明地面用途。

先冻结资格 **172/172几何相容**：将自然画布在既有footprint源中心(39,20)对齐，不挪动、缩放或旋转，原始alpha/颜色保留。这个锚点是明确的诊断约定，已证原版地面用途/实际锚点 **0**。只在目标(65,33)的固定MAP预测ID273上逐一覆一层，不构造底图笛卡尔积；同屏阳性(66,43)固定ID361。第二个既有失败格(69,36)只预留给发现命中的候选做留出验证。

使用现代解码器的premultiplied BGRA，固定source-over为每通道 `src + (dst*(255-alpha)+127)//255`，不重新拟合透明度、颜色、位置或容差。全1,600逻辑/6,400物理base与既有RGB5精确/四物理样本标准不变。**0/172**目标单层组合匹配，最少不同 **1599/1600** 逻辑像素，仅作诊断。阳性的零alpha对照 **1600/1600** 保留；所有172条非零组合也没有完整匹配，最少31/1600不同，不因为近似而接受。目标无发现命中，留出点 **0/1未评估**，不报留出失败。

此结果收束这个单层条件假设，未识别目标真实来源，也没有证明原版使用该blend合同。它不否定别的源记录、别的有证锚点、多层合成或原版特殊色彩/alpha消费。未把dust bitmap当已证地面层，没有继续参数/组合扩搜，渲染器与游戏逻辑未改；完整城市关联仍 **0/167**。

并行的输入来源核对确认当前原版PID12997的正常工作目录与对应资产路径。既有可重用证据只覆盖Anyang MAP；没有把旧VM复制核验当作当前Applications实例证明。仅比较当前实验实际涉及的 `China_Terrain.sg3/.555`、`destruction.sg3/.555`：**4/4对应文件SHA256相同、4/4尺寸/mtime稳定**。完整hash和真实路径保留本地，不入Git。这排除这些对应输入的磁盘字节版本差异；不是运行时文件句柄追踪，也不扩展为全部原资源一致结论。

`base_content_audit.py`的显式 `mode: single-layer` 私有manifest可复跑该对照：重新只读验证冻结MAP u32预测，读取已有raw base和部分alpha缓存，每次只有一张固定base，保留完整几何与数量。`source_over_fixed_base`拒绝非premultiplied源、非不透明base和底图笛卡尔积；采用uint32运算避免乘法溢出，保留输入数组。五条新回归覆盖零/full alpha、整数half-alpha舍入、全部alpha级别/输入不可变、非法输入和无底图组合，合计 **16/16**，未设/空根依旧 **2/2无site-packages SKIP**；可复跑真实结果与本地初算一致。合成fixture不计原数据进展。

下一项需要直接区分“冻结地面是否稳定的多源结果”和“未覆盖的资源几何/消费”：优先用同一原版实例对固定地面与阳性做最小稳定性观察，或取得来源明确的图层/锚点格式证据，而不是再把不明用途记录任意叠加。所有本次像素/协议/结果仍仅本地；无原版新输入、截图、保存或重启。


### 私有像素缓存的范围门禁

独审发现single、regular与single-layer三处私有缓存切片缺少负offset下界：自造三幅40×78 BGRA图的offset−24960可绕回第二幅，却保留第一幅的ID标签。此P2已解除，**3/3受影响读取路径**在切片前拒绝负offset；统一验证 `offset>=0`、`size>=0`、`offset<=len(blob)`、`size<=len(blob)-offset` 与实际读取长度。BGRA存储、offset和record长度也必须保持完整4字节像素；raw-single与masked-multibase先核对完整声明长度再映射。即使层记录不参与alpha候选，也先验证其记录范围，避免过滤隐藏坏缓存。

新回归用三幅不同颜色的自造图证明负offset不能以别的ID标签取尾部图，并覆盖合法非零offset、记录末尾截断、越界、像素内偏移、存储尾部残字节、raw/multibase完整范围与未选层记录。合计 **23/23**，新回归在修复前版本会失败；未设/空根仍 **2/2 SKIP**。两份既有真实缓存协议只在子测试进程注入核验根，修复前后完整JSON **2/2一致**：有限base目标0/32,585、alpha目标0/172与阳性保持。这是缓存证据完整性修复，不增加原版匹配，不改变源像素、色彩、几何或合成规则。


## Retained cross-installation input manifest

The four-file identity record above belongs to the fixed-alpha experiment only. An earlier independent review of d5f7915 had already reported equality of58 SG3 indexes and78 existing555 files across the two installations. That result survived in tool receipts, **not a saved cross-root hash manifest**; the review's `snapshot-manifest.json` contains source/document hashes and must not be cited as an asset manifest. This distinction corrects the later assertion that only4 files had ever been compared.

A single subsequent read-only pass now retains a traceable manifest for the exact declared SG inputs: **58/58 indexes＋75/75 existing referenced555 files =133/133 paired files**, matching relative path, size and SHA256. Nonempty logical records are resolved through legal backward mirrors and internal/external companion names, with the modern reader's same-directory/`555` lookup and root confinement; empty records do not create pixel references. Both roots have the same reference graph. Both lack `DATA/ChinaMapProj.555` for192 logical records, as already documented. The3-file difference from the earlier78 count reflects this pass's **actually referenced existing-file scope**, not three new missing resources; those other files are not rehashed here.

The manifest covers **351,638,509 bytes per installation**. Relative to the alpha record's4 files/20,511,535 bytes, its retained scope adds129 file entries/331,126,974 bytes per installation; these are **not historically new comparisons**. It includes all30 archives/30 existing pixel dependencies used by the prior finite-base pool, with0 missing dependencies in that subset. Source-file metadata stayed stable during the reads; this is a per-file audit, not a simultaneous filesystem snapshot or runtime handle trace. The corresponding on-disk resource-version branch is closed; image selection, generated/composed sources and consumer semantics remain unproved. No additional full decoding, pixel export, download or resource copying is performed.

Aggregate manifest invariants pass **8/8**; unset/empty `EMPEROR_GAMEDATA_ROOT` each SKIP successfully (**2/2**, including without site-packages). Original reads use an explicit root only in each child process. The full per-file path/size/hash and reference manifests stay in the local `cross-install-input-manifest` evidence directory, outside Git. The repository records **1/1 retained manifest** plus these aggregate bounds; it does not commit original assets or hash dumps, claim new decoded images, or extend the4-file experiment's scope retroactively.

## PNG input calibration

Raw SG3555 and PNG channel values require an explicit comparison representation. The existing exact348 control contains a4,064-byte Display ICC plus cICP[12,13,0,1];three new desktop screenshots instead carry sRGB intent0. Untagged Library copies preserve9,781,248/9,781,248 RGBA pixels across3/3 originals,so their representation is linked through exact pixels;missing profiles otherwise remain unknown. Pillow/OpenCV agree22,822,912/22,822,912 pixels across seven files. Four distinct frames each retain568,504/568,504 raw2× world blocks;no interpolation is observed there.

The [bounded input calibration](MAP.md#exact-template-discovery-and-png-input-calibration) freezes new-sRGB→old-embedded-Display,perceptual intent0,flags0,LittleCMS2.17/Pillow11.3.0. Decode RGB8,apply that standard profile transform,then shift right3 for RGB5;no resampling or score-selected matrix/intent/tolerance is used. This tests representation compatibility,not an intrinsic SG3 ICC space or the engine's colour rule. Known-positive Display→sRGB→Display roundtripping changes source errors0/7,988→660/7,988,showing strict RGB5 is not preserved automatically. The unchanged2,983×6,025-position domain has0 exact source/base hits both before/after conversion;minimum base errors change6,312/6,400→1,256/6,400,but are not matches. Complete error distributions and limitations remain in MAP. Old failures stay unchanged;all ICC/pixel derivatives stay private,and cross-profile raw equality remains unproved.

### Forward source representation

Ten old exact controls support comparison RGB8=`RGB555 q << 3` at82,556/82,556 opaque pixels;native `(q << 3) | (q >> 2)` agrees0/82,556 raw pixels but retains their RGB5 values. This is an observed capture/source representation model,not a parser correction or an intrinsic ICC space for SG3. The native decoder stays unchanged.

[PNG3](https://www.w3.org/TR/png-3/#cICP-chunk) specifies Display P3 for cICP[12,13,0,1] and gives understood cICP precedence over ICC. The embedded and standard profiles have identical colourants but their fixed forward outputs differ on7/32,768 zero-filled RGB555 triplets after RGB5 quantization,max raw channel difference1. The declared primary path therefore follows cICP,not a score-selected profile:zero-fill RGB8→standard Display P3→sRGB,intent0,flags0,then2× and RGB5. Same-path old source/reference predictions agree82,556/82,556 RGB8 pixels and recover348;this proves implementation consistency only.

In the same bounded2,983×6,025 new-image domain,complete source/base hits remain0/17,972,575. At the declared794 position,changed-base agreement is4,524/4,544 with20 one-step errors;all1,856 unchanged-painted pixels still disagree despite remaining identical between frames. Whole source/overlay agree4,580/6,456 and9,092/12,480. The [disjoint old/new partitions](MAP.md#forward-source-representation-and-unchanged-pixel-partition) retain these errors,nonpainted changes and coverage limits. Prior raw/inverse negatives are representation-confounded,not global794 exclusions. Coverage/order,capture precision and absolute saved-cell anchoring remain open;no tolerance or layer fitting follows.

### ColorSync RGB8 implementation and complete fixed-source score

The20 LittleCMS changed-base residuals share one RGB555 input colour and one observed output;that colour is outside the seven ICC/cICP RGB5 differences. A fixed installed public [ColorSync API](https://developer.apple.com/documentation/colorsync/colorsynctransformconvert%28_%3A_%3A_%3A_%3A_%3A_%3A_%3A_%3A_%3A_%3A_%3A_%3A%29) probe follows the official SDK `ColorSyncProfile.h`/`ColorSyncTransform.h` contract. Both implementations receive identical serialized Display P3/standard-sRGB ICC bytes. `ColorSyncTransformCreate` uses perceptual intent0 on DeviceToPCS/PCSToDevice,BPC false and documented default Best quality,with no preferred-CMM override. `ColorSyncTransformConvert` uses RGB8 integer components,no alpha,default byte order,width×3 row stride and no conversion options. No application rounding,intent/profile choice or tolerance follows the result.

On macOS26.5.2/build25F84,ColorSync matches1/1 unique residual colour and20/20 repetitions,including a20-input batch;LittleCMS predicts blue one raw step higher. Controls pass7,988/7,988 RGB8 pixels for348 source/reference and full-batch/palette agreement,and841/841 for each P3/sRGB identity. The input set contains840 old-control colours plus the target. On the840 controls,the two implementations agree726/840 RGB8 and823/840 RGB5 outputs,max raw difference1. The serialized/reopened LittleCMS reference also differs from the retained prior in-memory-profile result at40/82,556 old-control pixels,all one-step RGB5 differences;the target's high-blue result is unchanged. These differences are retained. The point result supports an implementation hypothesis,not20 independent colours or proof of the real capture chain.

A follow-up converts **every794 source pixel**,with source RGB8=`RGB555<<3` and the same frozen ColorSync contract,without a single-colour patch. Old P3 reference crops receive that same forward conversion;new sRGB channels remain as captured. Original raw change masks,alpha,declared positions and2× placement stay fixed. Old348 still matches7,988/7,988 opaque and6,400/6,400 public pixels in RGB8. The [complete fixed-source comparison](MAP.md#colorsync-complete-fixed-source-comparison) gives:

| New sample predicate | RGB5 equal / all physical pixels | RGB8 equal / all physical pixels |
|---|---:|---:|
| Changed public base | 4,532/4,544 | 4,240/4,544 |
| Unchanged public base | 0/1,856 | 0/1,856 |
| Complete opaque source | 4,588/6,456 | 4,292/6,456 |
| Whole source-over-before canvas | 9,100/12,480 | 8,800/12,480 |

All20 prior changed-region errors disappear,while12 new RGB5 errors appear at three input colours,each with maximum raw channel error1;none is dropped. Thus4,524/4,544 was not simply promoted to4,544/4,544. A same-byte-profile LittleCMS whole-source control retains the prior RGB5 scores,so its preserved baseline is explicit. Whole ColorSync prediction still fails:3,380 errors=1,856 unchanged-painted+12 changed-painted+1,512 nonpainted. Other840-colour controls and every raw/inverse/LittleCMS result remain preserved. No candidate or position search is rerun for ColorSync,and no other parameters are tried. Captured-channel precision/model,coverage/order and absolute saved-cell anchoring remain unproved;complete scenes stay0/167. Profiles,pixels,API helper and all per-pixel differences remain private.


### Complete base/top decomposition in the separated ground discovery

The [bounded neighbour replay](MAP.md#separated-neighbour-identification-and-complete-top-coverage) directly reconstructs all585 declared nonmirrored type30 `China_land1.bmp`/`China_land2.bmp` single-cell canvases from their3,200-byte public base plus the remaining public RLE stream. Complete native base/full byte checks pass585/585 each;228/585 tops are nonempty,0/585 overlap their own public base. This content-defined split does not use animation offsets or add a source family. Frozen RGB555<<3/ColorSync conversion preserves841/841 colour controls. `scripts/colorsync_rgb8.cpp` retains the authored public API helper so the read-only manifest replay can regenerate that representation;profiles and derived pixels stay private.

Whole natural tops240/242 retain132/1,980 and148/1,888 RGB5 conflicts. Their partial coverage and the1,755-placement opacity upper bound are recorded in MAP;neither proves the original drawing order,an actual selector or a complete scene. Static RLE decomposition supplies no animation playback semantics. No runtime parser/renderer or CitySimulation/EMP1 changes follow.

The subsequent [centre-removal check](MAP.md#centre-old-top-removal-necessary-check) retains241 and325 as exact aliases on1,748 exposed pre-state base pixels. Their complete source canvases are not interchangeable:241 has a2,116-physical-pixel RLE top,325 has none. The former's original alpha reaches all1,512 non794paint and496 outside-canvas changes,but keeps52/2,116 full pre-state top conflicts. This is necessary geometric compatibility,not a post-selected source identity or permission to erase unknown background. No alpha/offset/colour edits or animation inference occur;the reveal source remains unknown.

A subsequent [rear-material check](MAP.md#rear-material-identification-behind-the-centre) uses the same585 records at three fixed positions,excluding complete centre241/325 alpha and all other possible neighbour support. The exposed2,844/2,688/1,824 physical pixels yield0/585 exact candidates each. Diagnostic244/246/240 minima retain16/20/12 RGB5 errors,all maximum raw channel difference1;none becomes an identified source. Original alpha,colour conversion and anchors stay unchanged. No independent reveal material or new conditional redraw is supplied,while all prior source/top conflicts remain recorded.

The [four conditional replacement models](MAP.md#four-conditional-old-top-replacement-predictions) allow those preselected near sources as explicit unconfirmed hypotheses,without changing `exact=false` or their48 identification errors. Three complete rear records compose over unknown;the retained pre-state has a hole defined only by the complete original241/325 top alpha. Complete794 and natural front tops follow one predeclared depth order;front246 is a separate unconfirmed branch. Rear source alpha covers2,116/2,116 old241-top pixels,so the resulting full ROI is predictable32,000/32,000 with0 unknown. The implementation preserves full denominators if future holes remain;it never copies post-state colour or alters source alpha. Full rear-record and optional-front conflicts remain in MAP alongside all previous metrics. Every one of the four complete predictions still fails;this is no SG3 selector,engine draw-order or independent-scene proof.


### Native diagnostic component composition and provenance

The [pure-source local delivery](MAP.md#pixel-provenance-and-pure-sg3-native-local-delivery) uses the existing native decoder,`renderSG3SingleCellCanvas` and shared CGImage conversion. The generic diagnostic scene API accepts only caller-declared logical IDs,full/natural-top components,centres and order. Top extraction validates the complete original record,then reuses the public native RLE reader at `offset+uncompressedLength`;it does not subtract base alpha or infer visibility. An empty top remains transparent only after original-source validation. Internal,nonmirrored,binary-alpha type30 single cells are the explicit supported scope;other cases refuse without substitution. Animation offsets and playback rules are not used.

Every output pixel has a final-producer label (0 unknown,1..N manifest layer),and all pixels start transparent. There is no screenshot/background input. The private seven-layer scene creates1/1 CGImage/PNG and covers23,968/32,000 ROI pixels;the other8,032 are transparent. Under the unchanged comparison-only RGB555<<3/ColorSync hypothesis,23,436 match and532 conflict in that full ROI;context coverage is31,156/86,400. Actual native RGBA and producer labels each match86,400/86,400 independent source-composition samples. Native raw RGB8 retains the decoder/shared DeviceRGB contract;fixed scoring conversion is a separate copy,not an engine colour correction. Candidate IDs/order remain unconfirmed and full scenes stay0/167.

The earlier edit prediction's provenance is separately10,816/32,000 SG3 plus21,184/32,000 retained pre-state pixels;its36 errors are no full native reconstruction metric. Complete target denominators,larger pure-source conflicts and all historical controls remain in MAP. Private scene metadata,PNG,producer map and all pixel derivatives stay outside Git. No new original assets are decoded into the corpus metric,and no production App/parser/CitySimulation/EMP1 behavior changes. Native scene/reference checks pass67/67 per Release/UBSan,existing SG3 checks78/78 per mode and shared CGImage checks4,138/4,138.

The [output identity preflight](MAP.md#output-identity-preflight-and-alias-protection) repairs the native scene PNG/producer alias P2 before either file is created. Parent canonicalization,existing-inode equivalence and whole-set freshness validation preserve old outputs;the renderer and original SG3 components are unchanged. Native RGBA and source labels each remain86,400/86,400 identical,and the existing Library PNG requires no replacement.


### Peripheral full-source coverage without new renderer logic

The [peripheral expansion](MAP.md#peripheral-base-coverage-with-pre-state-source-hypotheses) uses only the existing585-record domain and native diagnostic scene entry. Public base geometry gives unique owners to all8,032 baseline unknown pixels:three already top-only positions contribute7,688 when upgraded to complete sources,and six new peripheral owners account for344. This is a nine-position minimum for public-base completion,not an arbitrary top-combination minimum. Six fixed pre-state exposures each contain1,748 pixels outside the target;all3,510 candidate rows are retained. Two new near sources stay `exact=false`,the left241/325 pair remains ambiguous,243 is a separately frozen exploratory case,and two unsupported cells receive no source.

Complete natural sources and a fixed depth order increase actual SG3-generated ROI coverage23,968→31,856/32,000 under both retained243/left-alias variants. RGB5 partitions are31,588 equal＋268 conflict＋144 unknown or31,404＋452＋144;the144 unknown pixels exactly occupy the two unsupported public-base owners. All old and new whole-component conflicts remain recorded. Every604,800/604,800 native RGBA pixels and producer labels agrees with independent source composition across seven models. No parser,renderer,colour/alpha contract or production selection changes;all private scene manifests/images stay outside Git,and complete cities remain0/167.


## Explicit local asset-sequence preview

The public SG table names animation count, signed X/Y offsets, reversible flag and speed ID; it does not establish a universal Emperor frame chain. The modern MIT [SGReader ID loop](https://github.com/bvschaik/citybuilding-tools/blob/ea749c6e8bfa14ccb2ce5f1565b8f0501124a053/sgreader/sgfile.cpp#L181-L198) consumes one dummy record, then physical IDs1..count; native vector index is physicalID-1. A negative mirror reference flips an image, not playback time. No original executable, disassembly or original-game operation is used here.

Six groups were selected before visual inspection, at most three building candidates and three walker candidates. Local annotated sheets retain every requested physical ID, bitmap name, dimensions, animation count/offsets, mirror, reversible byte and speed ID, including explicit failure slots. **377/377** exported metadata rows (376 unique records because one boundary repeats) decode;**3,393/3,393** metadata fields agree with an independent raw-index read. Bitmap names alone do not identify the content: the building candidates actually show floating debris and two platform/workbench figures, so verified separate building bases remain**0**. Those three ambient sequences show continuous local motion, with no separately identified static base. Each first record is a visible animated frame rather than a proven bottom layer. Their explicit sequences exclude the visibly different group/direction at the inspected boundary.

The three walker sheets show interleaved directions, disproving adjacent-base-plus-frame playback for these samples. A second sheet per walker inspects every frame of one fixed direction and the first frame of the other directions. Only those three local fixed-direction lists are accepted; the other direction timelines are not generalized from their first images. All exact lists, contact sheets and per-record metadata remain private outside Git. No universal stride, count-includes-base rule, semantic bitmap role or speed mapping is encoded in production source.

The App now accepts**1..256 explicitly supplied physical IDs** in the current package, retaining caller order and repetitions. It decodes the entire list before publishing; an invalid, empty or failed frame clears the result without compacting IDs. All frames use one fixed transparent union canvas, either raw top-left alignment or the explicit preview convention `(x,y)=(-rawOffsetX,-rawOffsetY)`. Signed offsets, mirror, count, reverse and speed ID remain visible. This preserves original decoded pixels but does not prove an original world anchor, extra base-layer composition or shadow-color interpretation. In particular, red shadow-marker pixels in the current decoder are retained rather than guessed into an original shading rule.

Native controls provide previous/next, pause/play and a user-selected**1..30 FPS** presentation rate. Endpoint wrap is explicitly a preview loop; neither the reversible byte nor speed ID determines order/time. Package/static-image changes clear playback; tab changes and normal termination stop the timer. Preview caches are bounded to32MiB source frames plus32MiB normalized frames,256 frames and2048-square canvas extents. SG3/555 decode input budgets remain the existing decoder's bounds. No sample ID or original asset is embedded in the App, and no CitySimulation/EMP1 or city rendering path changes.

Local original-data preview advances**0/6 to6/6** supported explicit lists:3 walker and3 ambient,**122/122** decoded frames, source-pixel preservation checks and native CGImages. The common canvas changes at**116/116** adjacent pairs. The two archive/companion pairs remain byte-identical**4/4** across the metric run; Release/UBSan reports agree. Native authored tests pass**42/42** per mode, covering strict IDs, physical/vector indexing, explicit order/repetitions, signed placement, complete pixel canvases, mirror versus temporal order, empty/missing/failed-frame rejection without partial publication, cache/extent budgets, stepping and rate limits. Fixtures are authored and add no original-data coverage. Wrapper/native unset/empty checks successfully SKIP**8/8**, before manifest or asset access.

New App checks pass**36/36**: first/last/next transitions for all six lists, timed advancement/stable pause, raw/offset canvas selection, invalid/maximum preview rate, invalid lists, missing companion, archive clearing, tab pause and static-selection clearing. All**344/344** tested input files remain unchanged; the test App exits normally. Packaging retains83 source fingerprints and28 compiled units with strict ad-hoc signing and no original assets. These are asset-preview checks, not original timing, all-direction animation, complete buildings or dynamic city/gameplay coverage.

Run `python3 -B scripts/sg3_sequence.py test [--mode undefined]`. For real samples use only a local manifest: `EMPEROR_GAMEDATA_ROOT=/absolute/owned/root python3 -B scripts/sg3_sequence.py metrics --manifest /absolute/local/sequences.json`; its shape is `{"sequences":[{"archive":"DATA/YourArchive.sg3","physical_ids":[1,3,2]}]}` (1..6 explicit lists). The IDs in that schema example are arbitrary syntax, not a real animation rule. The new versioned App path is in README; all earlier deliveries are preserved.

Independent review of5817335/aaa5512 reports no P1/P2. The retained authored-only `review_tests/` suite is byte-identical to the independently executed test sources:Release/UBSan each validate960 complete scalar-oracle canvases (2,958 assertions) and33 checks using10 unchanged App callbacks with a real Foundation NSTimer loop and fake controls. This does not replace real CGImage or GUI evidence. The same suite independently closes SAV big-endian serialization48/48 and six positive controls;the old failing version was retained as the regression contrast. Re-run with `python3 -B review_tests/run_review.py --source-root /absolute/checkout --out-dir /absolute/private/output`;the bounded runner removes the real-data root from child environments. These passed flows are reused here because the production code and extracted callbacks are unchanged,not rerun for another count. ASan also fails to initialize for an empty program in the review environment;no ASan/leak pass is claimed. The current integrated package receives its own original-source GUI sweep and media/error/termination checks,with the recommended launch path in README.

The [explicit manual building candidate bridge](SAV.md#explicit-manual-sg3-candidate-preview) consumes an already-decoded static SG3 image selected inthe existing browser. Its physical ID remains1-based (vector index0 corresponds toID1),withno compaction ofempty/failed entries. It does not use animation offsets asa static city origin orassign bitmap names tosemantic building types. Manual preview/configuration acceptance andconfirmed original object-image binding are separate;confirmed binding remains0.

A bounded local visual review advances **0/8→8/8 static base canvases** in the explicitly named `China_Safety.bmp` category of `DATA/China_General.sg3` (physical IDs1538..1727;8 type30 bases among190 records). Existing local image directories were checked first;they contained no Safety-base contact sheet,so the existing decoder exported this category only. Actual pixels select **ID1559,158×132** as the preferred well-like candidate:round open stone basin/well mouth,bucket-like vessels andbamboo/wood surroundings. **ID1538,158×93** is a weaker water-facility alternative witha dragon fountain/statue andround pool;the other6 bases are roofed buildings/towers. This is visual triage,not a proven semantic selector oranimation interpretation. Both candidates are manually placed over the real saved Well record (slot39,type72,coordinate29,38,2×2) in the existing App,andboth metadata-only configurations reload successfully **2/2**. A same-record `China_Terrain.sg3` ID466 rock remains the negative control. The three explicit cases render3/3 CGImages/configuration roundtrips;confirmed bindings remain0 andthe original game is not operated. Candidate configurations,raw exports,contact sheets andApp screenshots remain private/local. Before any original comparison,freeze this source/record/image choice;check object identity first,thenfootprint registration,anchor,shadow/occlusion andanimation separately.

## Exe building animation consumer

The [SAV19 building animation trace](SAV.md#sav19-building-animation-overlays) closes a bounded Emperor consumer for all11 animation-bearing types among the27 currently bound building types. It does not generalize the earlier ambient/walker preview lists. Owned exe SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`; cited file offsets=VA−0x400000.

`0x470A34` tests base SG+30;`0x418C79..0x418D37` selects positive indices1..count, and`0x429903` draws **base physical ID+frame**. Count excludes the static base. Current bases are unmirrored,nonreversible,speed4/5; full chains across enabled occurrences resolve/decode **954/954** frames (**197 unique**),with0 failures. Clay,Mill andMusic chains use supported raw type0,other chains type256; bitmap family,dimensions andabsence ofmirror/tile declarations are validated independently.

For view0 ordinary virtual+120=`0x4298C0`,placement consumes the **base** record's signed34/36 offsets andheight,not the frame's offsets: **(scanX+base.offsetX,scanY+base.offsetY−base.height+20×(side+1))**. Horizontal half-width temporaries cancel at`0x4299D7..0x429BFD`; vertical side branches are`0x429C11..0x429D70`,viewport20/40 geometry`0x469820`. The existing projected cell centre differs fromthe scan origin by(39,20). These fields remain animation-only; static MAP origins andthe explicit asset preview convention are unchanged.

The saved per-cell byte supplies low7-bit frame andhigh-bit reverse direction;SAV19 persists it atterrain+363,888. `0x418AA0` computes51 speed flags from`timeGetTime()` (`0x536B4D..53`),interval20×speedID ms;eligible draws advance one step without catch-up. Reverse playback repeats both endpoints. Native caller tick defaults0 andpreserves the SAV phase;nonzero ticks use an explicit regular-draw preview timeline withfresh clock origin,not a persisted game tick. Full gating,serialization,time bounds andthe11-type frame/offset table are in SAV. Walkers,alternate views,height occlusion,shadow fidelity andoriginal-screen agreement remain unresolved.

## Exe archive selection and Well record numbering

The later [Well static-base trace](SAV.md#exe-cited-well-static-base-image-binding) closes **1/1 semantic type and2/2 supplied saved Well occurrences** by executable evidence. It selects General slot130/code0x482 or slot131/code0x483; those headers name physical records1559 and1538 respectively. No additional pixel search or original-game operation is used. Both branches pass the independent metadata contract and native decode **2/2**; saved records choose1559 **2/2**, and the existing explicit scene placement yields2/2 native CGImages. Original-screen image, anchor, shadow/occlusion and animation fidelity are separate and unverified.

All VAs below refer to owned `Emperor.exe` SHA-256 **`0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`**. For these initialized sections, file offset is **VA−0x400000**. The tileset→filename map is **built as a41-pointer stack array**, rather than read from a contiguous static pointer table. **FUN_00475B60 @0x475B60** fills it at **0x475C3B..0x475D5A**, then passes it to **FUN_005CCDF0 at0x475D65**. Slot2 is written at **0x475C4B** with string **VA0x82B18C/file0x42B18C=`China_General`**. **FUN_005CCDF0** selects `array[currentTileset]`; **FUN_005CCF70** supplies that index and index<<9 to **FUN_005CD1F0**. The loader appends the `.sg3` extension; these are filename stems.

| Tileset | Initialized filename stem | Pointer-store VA / string VA |
|---|---|---|
|0|China_Unloaded|0x475C3B /0x82B1AC|
|1|China_Interface|0x475C43 /0x82B19C|
|2|China_General|0x475C4B /0x82B18C|
|3|China_Terrain|0x475C53 /0x82B17C|
|4|China_Mon_Temple|0x475C5B /0x82B168|
|5|China_Mon_Tumulus|0x475C63 /0x82B154|
|6|China_Mon_Grand_Canal|0x475C6B /0x82B13C|
|7|China_Mon_Splendid_Temple|0x475C73 /0x82B120|
|8|China_Mon_Earthen_Greatwall_1|0x475C7B /0x82B100|
|9|China_Mon_Earthen_Greatwall_2|0x475C83 /0x82B0E0|
|10|China_Mon_Earthen_Greatwall_3|0x475C8B /0x82B0C0|
|11..12|empty|0x475C93,0x475C97 /0x88EC4C|
|13|China_MapOfChina01|0x475C9B /0x82B0AC|
|14|SprAmbient|0x475CA3 /0x82B0A0|
|15|China_Fonts|0x475CAB /0x82B094|
|16|China_Elevation|0x475CB3 /0x82B084|
|17|Destruction|0x475CBB /0x82B078|
|18|China_Chinese|0x475CC3 /0x82B068|
|19|China_Korean|0x475CCB /0x82B058|
|20|China_Vietnamese|0x475CD3 /0x82B044|
|21|China_Khitan|0x475CDB /0x82B034|
|22|China_Mongol|0x475CE3 /0x82B024|
|23|China_Tibetan|0x475CEB /0x82B014|
|24|China_Xiongnu|0x475CF3 /0x82B004|
|25..37|empty|0x475CFB..0x475D3D /0x88EC4C|
|38|SprMain|0x475D44 /0x82AFFC|
|39|SprMain2|0x475D4F /0x82AFF0|
|40|SprMain3|0x475D5A /0x82AFE4|

This is the startup map, not a claim that every slot is always loaded or immutable: **FUN_005CCE80** can reload tileset16 as `China_Elevation_Dirt` (stringVA0x86A674). The Well API only needs the verified slot2; it does not extend unrelated ground dispatch or introduce a duplicate global archive resolver.

There are three numbering domains to keep distinct. A **code** packs tileset in bits9+ and its SG header group in low9. **T(code)** at0x408170 resolves the loader's group entry, then adds tileset×0x4000. A **native physical ID** is the on-disk record number, with dummy0 excluded and native vector index=physicalID−1. The original loader may trim its first200 system records: **FUN_005CD1F0 at0x5CD34F..0x5CD39A** tests nonzero tileset and first bitmap name `Zeus_system.bmp`, then subtracts200 from header group values at **0x5CD468..0x5CD471** before putting them into its tree. Publication at **0x5CD51B..0x5CD524** stores that normalized value−1. Thus the established `T=recordId−1+tileset×0x4000` uses the **loader-normalized record ID**, not necessarily the untrimmed physical SG record number. The native binding directly reads the physical SG header slot and does not subtract200 from its native vector index.

For the supplied General index, bitmap0 is `Zeus_system.bmp`, so group130/header1559 produces runtime low14 **1358=1559−201**, full word **0x854E**; group131/header1538 produces **1337=1538−201**, full word **0x8539**. These intermediate words are reproducible format facts, not serialized SAV image fields. Both resolve back to the physical IDs above. The consumer **FUN_005CE800 @0x5CE800** splits tileset and low14, chooses the tileset's runtime archive, and draws that record; the generic low14 consumer0x5CD8A0 retains the same namespace distinction.

| Branch | General imageIndex slot | Physical ID / native vector index | Independent SG format checks |
|---|---:|---:|---|
|predicate false,code0x482|130|1559 /1558|type30,width158,height132,tileSize2,uncompressed base12800 bytes,bitmap `China_Safety.bmp`,animation count20,speedID5|
|predicate true,code0x483|131|1538 /1537|type30,width158,height93,tileSize2,uncompressed base12800 bytes,bitmap `China_Safety.bmp`,animation count20,speedID4|

For each base, width **80×2−2=158**, height≥40×2, and uncompressed length **3200×2²=12800** agree with the independently saved/type-table2×2 footprint. Bitmap names are read through the record's bitmapId from **680+200×bitmapId**, not treated as per-image semantic names. The actual image association is supplied by the executable override; compatible dimensions/name alone would still be insufficient. Other building types in the24-byte table have not been bound by this change, since their state overrides and component rules require their own trace. Reproduce the86 authored/22 original assertions perRelease/UBSan with `scripts/building_image_binding.py`;it prints aggregates only and succeeds with SKIP for the data portion when `EMPEROR_GAMEDATA_ROOT` is unset/empty.

## Saved-building selector variants and format verification

The subsequent [complete observed-type trace](SAV.md#exe-cited-saved-building-static-bases) measures **22/27 observed live semantic types and927/1,065 live SAV record occurrences** bound through the same General tileset2. The27-type denominator includes2 entertainment-square occurrences without an ordinary footprint;26 types/1,063 footprints is a narrower placement count. This extension adds no filename inference orpixel scoring. Every type's constructor,vtable,operative selector/specialized writer,table row andsaved-field transport is cited in SAV. All executable references retain SHA-256 **`0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`** and file offset=VA−0x400000.

Packed-code group lookup and post-T record addition remain distinct. Houses useT(0x471/0x473/0x475)+(savedR&1),empty stalls useT(0x42A)+savedR%3,andHemp/Millet useT(0x431/0x42C)+saved stage+6×(savedR&1). Adding a variant to thepacked code would select a different header entry. P inWell/Inspector/Watchtower instead changes the code itself before T:0x482/483,0x486/487,0x488/489. R comes from theexe-cited serialized0xF1E780 grid,not theexisting public `mapperRandom` field;its exact transport is in SAV. No runtime PRNG call participates in these22 closed base selectors.

| Packed code(s) / variant domain | Header physical ID(s) → supported output IDs | Independent SG format contract / bitmap filename |
|---|---|---|
|0x471/0x473/0x475;+0..1|1509/1513/1517→1509..1510,1513..1514,1517..1518|type30;158×height≥80;tile2;base12,800;`China_Housing.bmp`|
|0x437|708|type30;158×95;tile2;base12,800;`China_Husbandry.bmp`|
|0x448/0x449|2789/2810|type30;158×92/140;tile2;base12,800;`China_Industry_2.bmp`|
|0x423|647|type30;398×289;tile5;base80,000;`China_StorNDist.bmp`|
|0x42A;+0..2|629→629..631|type30;158×80;tile2;base12,800;`China_StorNDist.bmp`|
|0x414/0x416|611/617|type30;158×123/114;tile2;base12,800;`China_StorNDist.bmp`|
|0x482/0x483|1559/1538|type30;158×132/93;tile2;base12,800;`China_Safety.bmp`|
|0x486/0x487|1618/1649|type30;158×193/194;tile2;base12,800;`China_Safety.bmp`|
|0x488/0x489|1680/1704|type30;158×187/198;tile2;base12,800;`China_Safety.bmp`|
|0x492|2046|type30;78×48;tile1;base3,200;`China_Government2.bmp`|
|0x4AD|825|type30;158×137;tile2;base12,800;`China_Husbandry.bmp`|
|0x43A|793|type30;238×192;tile3;base28,800;`China_Husbandry.bmp`|
|0x431;+0..11|2458→2458..2469|type30;78×height≥40;tile1;base3,200;`China_Fields.bmp`|
|0x42C;+0..11|2410→2410..2421|type30;78×height≥40;tile1;base3,200;`China_Fields.bmp`|
|0x484|1580|type30;158×136;tile2;base12,800;`China_Safety.bmp`|
|0x412|589|type30;158×137;tile2;base12,800;`China_Entertainment.bmp`|
|saved0x481|2232|type30;158×149;tile2;base12,800;`China_Religion.bmp`|

The geometry contract is width=80×footprintSide−2,height≥40×side,uncompressed base=3,200×side²; explicit nonzero tileSize must agree. The binder refuses negative mirrors,invalid archive versions/counts/header IDs,wrong caller archive,wrong bitmap family andvariants crossing bitmap families. The existing Well wrapper retains its previous geometry-only contract unchanged;its original-data tests independently check Safety metadata. All **57/57 per-type selector outputs** bind anddecode original payloads,including vacant/occupied house outputs,bothbranches for allthree P selectors andall12 stage/random combinations for eachcrop. Repeated house code outputs are counted pertype;57 is not the count ofunique artwork records. The corpus tests independently lock exact physical record distributions,not only bound counts.

Storage header records **0x424→644 (78×93)** and **0x425→645 (78×98)** are single-cell canvases;they do not meet savedWarehouse3×3/Trading4×4 geometry. Their specialized writers firststamp these images andthen overwrite8/15 component cells through0x5D5FF0. Markets,entertainment squares andwalls similarly requiretheir documented descriptor/component/neighbour rules. These five types remain **0/138 live records bound**;no footprint-sized image is invented fromone header record. Existingwriter0x4B7520's increment-per-cell semantics are distinct from0x4B72B0's same-word stamp.

The generalized preview produces **22/22 type previews andCGImages** using the existing compositor's explicitbottom-centre convention. Anchor,shadows,occlusion,animation andoriginal-screen fidelity remain unverified. Tests andprivate bite evidence are documented with theSAV selector contract;no original assets,code listings,images orderived binaries enterGit.

The later [SAV19 multipart closure](SAV.md#sav19-wall-and-multipart-building-closure) supersedes the five-type withholding above: **26/27 types and1,063/1,065 live records** now bind; **1,719/1,719 unique surface cells** place and decode. Executable SHA-256 and VA/file-offset convention are unchanged. Final storage images are one-cell components even though their saved footprints are3×3/4×4; image size is checked against each traced component, never the whole storage footprint.

| Exe-selected code / variant | General physical header / final IDs | Independent SG contract |
|---|---|---|
|Wall4B5 + neighbour/local-LCG variant0..12|370 /370..382|type30,78×height49..59,base3200,tile1,`China_Aesthetic.bmp`;13/13 outputs decode|
|Warehouse424; station425|644 /645|type30,78×93 /78×98,base3200,tile0 /1,`China_StorNDist.bmp`; origin cell only after component overrides|
|Storage occupied454 +4×(resource−1)+amountBand; empty456|1101 /1317|type30,78×height≥40,base3200,tile1,`China_Stor-bays.bmp`; all86/86 supplied storage component occurrences decode|
|Common-market pavement422 +(R&3)|632 /632..635|type30,78×40,base3200,tile1,`China_StorNDist.bmp`;24/24 new pavement cells decode; four linked2×2 stalls use their established42A/414/416 bindings|
|Entertainment4B0 +role/view table|603 /603..610 in view0|type256,tile0,`China_Entertainment.bmp`; dimensions65×95,99×76,69×95,99×76,68×75,71×75,57×44,57×44. The [SAV object-layer contract](SAV.md#sav19-entertainment-object-overlays) now places20/20 objects across2/2 records; these never become type30 surface stamps.|

For these entertainment objects, static top-left comes from the executable's role/view table atVA0x82BFE0, not SG record animationOffsetX/Y. The8/8 physical variants603..610 independently pass metadata and complete payload decoding. In view0 `0x44F86B→0x413960→0x5CD8A0` supplies scan-origin plus those signed offsets directly, with ordinary viewport clipping (`0x5297F0/0x5298A0`). Native centre-based projection converts the scan origin by(−39,−20). The compositor interleaves each type256 object with surface commands by anchor-cell depth and mode; the same source pixels and existing SG decoder are retained. The20/20 actual object occurrences decode without failures,including payload validation before offscreen culling. Original shadow treatment and complete original-screen fidelity are separate and unverified.

All new image choices cite their actual writers and serialized inputs in SAV. Market's generic48A branch is unreachable for its two common-market descriptor lists (all pavement args0). Storage uses direct per-cell overrides, wall uses0x4B72B0, and market mixes direct pavement writes with0x4B72B0 stalls. No newly supported type uses0x4B7520. Library calls remain explicit-root/archive operations and emit no assets.

## Figure frame advance

Executable SHA-256`0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`;code file offset=VA−0x400000. The authorized figure-logic trace closes the bounded shared primitive at`0x5CFE60`without assigning a universal time-per-figure-tick rule.

The routine resolves the supplied group code,reads signed i16 frame count at SG+30,and treats the caller's counter as **one unsigned byte**. It first resets an out-of-range counter to0 (`0x5CFE83..8D`). If speedArgument is0,it advances unconditionally;otherwise it reads u8 SG+58 and tests live flag`0x8901CC[100×SGspeed/speedArgument]` (`0x5CFE9F..B8`). An admitted advance increments and stores the byte,then resets it to0 if the new value reaches group length (`0x5CFEBA..C9`). Finally`0x5CFED5→0x5CFDF0`selects from the new counter and supplied direction. Therefore an out-of-range input resets to1 on an admitted advance for length>1,and0 on an ineligible one;byte255 increments to0 even for a group longer than255.

`originalFigureAdvanceFrame`accepts explicit51 current eligibility flags and supplied group metadata. It refuses nonpositive length,negative speed arguments andindices outside those51 flags. It never reads environment,wall clock or saved image words. `0x418AA0`refreshes the flags once before the outer simulation loop (`0x536B9E`);multiple fast-forward updates use the same flag set. Pheasant ordinary/actions31/32 use speedArgument0;action5 uses100. The exact call sites and [first-draw model](SAV_FIGURES.md#newly-verified-scheduler-callback-and-update-facts)are recorded with the per-type contract.

Authored checks distinguish reset-before-increment,reset despite ineligibility,group-end wrap,u8 overflow andscaled eligibility index8 from SGspeed4/speedArgument50. This primitive does not broaden the saved scene's tick0 contract or count as original-data update coverage on its own. The explicit [per-type update model](SAV_FIGURES.md#newly-verified-scheduler-callback-and-update-facts) now computes29/192 states (before7/192):kind13 stays7/7 using its own three-updates-per-frame rule;Pheasant action31 adds22/69 after target/link,cooldown andidle-state updates. Pheasant group4C2C or4C2B is chosen from the resulting action andterrain beforethis helper advances the frame withspeedArgument0. Updated images decode29/29 with0 failures,andindependent selector consistency is29/29;there is no original post-update oracle. SG3 parsing/decoding anddefault saved scene rendering are unchanged.


## Bounded cross-frame sprite cache (2026-10-24)

The native v5 App now owns a synchronous `SG3SpriteCache` across candidate surfaces. The existing decoder separates dependency/mirror resolution from pixel decoding; `decodeSG3Sprite` retains its original public behavior. Cache keys contain the resolved companion path, all decode-consumed record parameters and mirror parity. Each complete render checks readable regular-file identity, size, nanosecond modification and change times; replacement or change invalidates retained entries. The file is checked again after a fresh decode. Missing/unreadable dependencies and failed decodes never become cached successes. Different roots and changed SG parameters cannot alias. This is ordinary local-resource freshness, not a security sandbox, filesystem snapshot or cryptographic tamper guarantee.

Retained immutable BGRA pixel capacity is limited to32MiB and metadata to2,048 entries using LRU eviction. Frame-local render caches retain shared ownership until that draw completes, so eviction cannot dangle a pixel buffer. Their existing64MiB budgets remain;32MiB is not a total process-memory cap. Source archive/scene preparation remains fresh for each candidate. Painter order, clipping, premultiplied alpha, nearest-neighbor sampling and failure-before-commit behavior are unchanged. No asynchronous rendering or Metal sprite backend is introduced. The object pass still replays bases when overlays exist; this work reuses decoding, not that raster work.

`render_cache_tests.cpp` passes103/103 authored checks in both Release and UBSan: mirror/external alpha, same-name roots, changed index parameters, same-size/same-mtime replacement, missing/truncated data, shared ownership after eviction, entry/pixel ceilings and recovery. Actual authored overlay rendering produces decode-failure and invalid-command counters, and the native publication gate now rejects both, matching the failure classes counted by strict playback. These are authored tests, not original event coverage. Existing SG3 decoder tests remain78/78; surface adapter tests82/82 per mode.

The original-data comparison uses one legally supplied empty SAV19 source plus native-command-created states containing0,6 and54 objects near the test camera. Each state is rendered at1×/2×,816×620 pixels,camera centers(83/84/85,58),20 frames. Cache on/off results match120/120 complete505,920-pixel images per mode; save/read preserves pixels and encoding. These scenes contain0 independent overlay objects,so no real-data overlay claim is made. Unset `EMPEROR_GAMEDATA_ROOT` exits with SKIP.

### Repeatable CPU comparison

Apple M1 MacBookPro17,1,16GiB,macOS26.5.2(25F84),Apple clang15.0.0 arm64,Release `-O2`. After compilation ended,three serial runs repeated the comparison:360/360 frames matched. The table is the median of each run's19 warm-frame mean; each case's first frame starts with an empty application sprite cache. The OS file cache is not flushed. All cases still prepare a fresh scene/surface. Times exclude NSImage conversion,AppKit presentation,input and simulation; they are not FPS.

| Objects / scale | Without retained cache | With retained cache | Warm raster reduction |
|---|---:|---:|---:|
|0 /1×|24.97ms|17.76ms|28.9%|
|0 /2×|23.65ms|16.36ms|30.8%|
|6 /1×|25.14ms|17.81ms|29.1%|
|6 /2×|23.78ms|16.39ms|31.1%|
|54 /1×|25.04ms|17.72ms|29.2%|
|54 /2×|23.97ms|16.53ms|31.0%|

Projection remains0.07–0.09ms and resource/scene preparation2.90–3.03ms. Cold cached raster costs27.15–28.92ms versus23.57–25.60ms uncached: initial validation/insertion has a cost. Across three runs,hits improve0/101,520→96,444/101,520;5,076 cold decodes and0 subsequent decodes. Retained pixels are5,418,232–5,681,616 bytes(5.17–5.42MiB),279–284 entries. The combined benchmark process samples RSS23.8–49.2MB; this is not an App soak or a cache-only allocation measurement. Dependency resolution still consumes roughly11ms/frame; archive/scene reuse,ordered draw-list extraction and eventual Metal quads remain separate optimizations. No whole-corpus decode or dense animated-figure claim is added.


## SceneDrawList and real-scene offscreen Metal bridge (2026-10-24)

Stage45 adds an optional capture at the existing grid/object raster loops. `SceneDrawList` contains the target dimensions,numerical background,immutable decoded sprite owners,and an ordered vector of `{sprite,left,top,width,height}`. The CPU's existing rounding computes final integer coordinates and dimensions;vector position is final painter order. The object pass discards the preliminary base list and records its own interleaved base/object order. No GPU-side depth inference or sorting by guessed building metadata occurs.

`SG3DecodedSprite.identity` is a process-local monotonic identity for an immutable decoded resource. Cache hits retain it;eviction/redecode or source-version invalidation creates a new identity. IDs never wrap into reuse:exhaustion leaves an unpublishable zero identity. Lists hold shared ownership of the pixels,not raw SG archive pointers or recycled addresses. Resource cache ceilings remain32MiB/2,048 entries. Captured lists independently limit131,072 commands,16,384 resources and128MiB retained pixel capacity;these are not a whole-process memory cap. Lists carry no OS/GPU objects and do not read assets when replayed.

The existing renderer has two compositing steps:ordered sprites onto transparent black,then that entire layer over the numerical background. Integer round-half-up is not associative. A hand-checked one-pixel regression demonstrates the difference:two black alpha1 draws over opaque gray64 produce gray63 with the established two-stage path,versus gray64 when flattened onto the background. The new independent CPU list rasterizer and the offscreen adapter preserve both steps. The adapter calls the unchanged `metal_scene_prototype` twice,using BGRA8Unorm,first for the sprite layer and then for the layer-over-background composite. Each item's prototype depth is its final vector ordinal. The prototype's fixed-function and programmable paths both remain available.

This bridge deliberately uploads and reads back each pass synchronously. It copies pixels to the prototype's owning input structures and exposes named validation/Metal errors. It is a correctness adapter,not an App GPU backend or a performance improvement claim. Invalid coordinates/resources,non-premultiplied pixels,decode failures or unresolved geometry cannot publish a captured list. The ordinary renderer output and native transaction gate remain the CPU fallback;the App does not call the verification adapter. Asynchronous FrameKey/session/camera publication,texture residency,AppKit/CAMetalLayer color matching and on-screen presentation are still separate work.

### Original-data verification

`scripts/scene_draw_list.py --mode release --output-dir /tmp/emperor-draw-release --metal` builds and runs the checks. `--mode undefined` adds UBSan;without `--metal` only CPU replay runs. Real inputs come only from `EMPEROR_GAMEDATA_ROOT`;unset is successful SKIP. The current explicit local sample profile uses three SAVs:the empty source used by the native loop,the observed70-resident tutorial snapshot,and the original trade snapshot. Four render states are tested:empty,one native-command-built six-object city,and the two unchanged occupied SAVs. The native-built state tests original-art rendering,not original gameplay compatibility.

On Apple M1,macOS26.5.2(25F84),Apple clang15.0.0,Release and UBSan each pass:

| Comparison / invariant | Result per mode |
|---|---|
|Authored list/order/rounding/negative-input/resource-lifetime checks|24/24|
|Default renderer versus capture-enabled renderer|20/20 frames identical|
|Independent CPU draw-list replay versus existing renderer|20/20 frames;7,155,270/7,155,270 pixels|
|Fixed-function Metal versus existing renderer|20/20 frames;7,155,270/7,155,270 pixels|
|Programmable Metal versus existing renderer|20/20 frames;7,155,270/7,155,270 pixels|
|Replay after surface destruction and cache eviction|20/20|
|Warm immutable resource identities|681/681 resource occurrences retain identity|
|Invalid camera rejects a new capture without returning an old list|20/20|
|Prior cache regression and pixel/save-read checks|103/103 authored;120/120 complete505,920-pixel frame comparisons;byte-exact save/read|
|Prior surface adapter regression|82/82|

The20 views include1×–4×,816×620 and odd127×95 targets,fractional camera centers,and explicit2×/4× saved-figure focus. There are972 partially clipped draw occurrences and11 actually visible overlay draw occurrences across these views. The occupied SAVs retain their existing21/21 and7/7 placed/live figure counts;this is saved drawing,not a new simulation handler. All used sprite pixels satisfy the premultiplied contract. The Metal total is40/40 comparisons per mode (20 per blend path),not40 distinct cities. No scene image or pixel dump is emitted or uploaded.

All53 compiler-derived source dependencies,13 compiled object files and each exact test binary are bound locally. The driver hashes140 original data inputs before/after;140/140 are unchanged. The prototype's7/7 source files remain unchanged. Stage44's App and nine older delivered packages remain preserved;no App is rebuilt or opened in this increment. UI changes in `native_game_chrome.hpp` belong to the separately assigned UI work and are not edited or included in this test target.

Remaining prototype boundary:one uniform integer scale per pass and origins within±4096. Actual tested lists satisfy both;the adapter explicitly refuses wider unsupported inputs and preserves the CPU route. The production list itself allows its bounded integer-origin contract and per-item dimensions. A future GPU backend should consume the owned ordered list directly and keep the two composites on GPU,without this verification adapter's intermediate readback. Resource identities solve pixel ownership only;they do not replace the still-required asynchronous session/revision/camera FrameKey. No original event gate is filled or bypassed;strict normal simulation remains retained0/6.


## Frame admission contract before App Metal integration (2026-10-24)

Stage46 supplies `scene_frame_gate.hpp`, independent of the App, GPU, filesystem and save-game types. `SceneFrameKey` holds `sessionEpoch`, `revision`, `sceneDigest`, `cameraSeq` and `cacheGeneration`; `SceneFrameTicket` additionally holds `requestSerial` and target width/height. An identical-key retry gets a new request serial. Reloading the same source advances the epoch. Camera, fit, layout and backing-scale intents advance the camera sequence; resource-root/source-version/device changes advance the cache generation. Safe LRU eviction alone does not invalidate an owned frame. These are process-local lifecycle values, not new fields in `.encity`.

The API is a set of pure value reducers. `changeSceneFrame` invalidates outstanding intent for BeginSession, Camera, Resources, Cancel and Close. `requestSceneFrame` creates a new pending ticket. `checkSceneFrameTicket` checks every identity field and requested dimensions; `mayFallbackSceneFrame` permits CPU fallback only for the current ticket. `consumeSceneFrame` additionally checks actual output dimensions and consumes a successful ticket exactly once. A failed or stale completion cannot clear another pending request. Invalid new dimensions cancel the older intent. Counter overflow latches a terminal Exhausted state, never wraps into a reused identity. Closed owners cannot reopen with these reducers.

The future App owner must assign reducer results on its main thread and must never restore an earlier gate state when a candidate city/load fails. The old city can remain visible while the new lifecycle identity is retained. GPU callbacks require a weak App-owner lifetime as well as this ticket: a numeric gate is not a lifetime-safe pointer or synchronization primitive. On a current GPU error, the CPU result still passes the same final admission check. Consume at the last publication boundary, after rendering is ready, not merely when a callback is scheduled. This module contains no city mutation or presentation, so transaction rollback and actual on-screen timing remain separate integration obligations.

`scripts/scene_frame_gate.py --mode release --output-dir /tmp/emperor-frame-release` runs authored checks; `--mode undefined` runs UBSan. Each mode passes **309,892/309,892** checks, including all **24/24** completion permutations for four requests and all **15,625/15,625** length-six histories over request/cancel/camera/resource/reload. The independent history oracle tracks only the newest issued token index. Direct cases cover all five key fields, retry serial, both ticket dimensions, wrong actual output dimensions, same-source/revision reload, failed replacement, current CPU fallback, cancelled/stale fallback, duplicate completion, shutdown, valid target limits, and four independent uint64 counter exhaustion boundaries. No assets are read, App/GPU run, or original-data progress claimed. The runner binds both compiler-derived source dependencies, the test driver and exact binary per mode.

The renderer contract remains: a strongly owned immutable `SceneDrawList`, exact ordered integer rectangles, BGRA8Unorm non-sRGB premultiplied pixels, nearest sampling, transparent sprite layer followed by layer-over-background. A persistent backend should return a strongly retained completed texture, keep both passes on GPU, bound its texture cache and at most two accepted in-flight renders, and invoke exactly one completion for each accepted submission. It must not automatically present, use normal-path readback, or own App state. The App owns CAMetalLayer, CPU fallback and final admission. Per-item scales and clipping beyond the old prototype's±4096 origin limit still require backend coverage. AppKit system-font text/overlays remain independent.

No App source, default renderer, save version, existing cache/prototype or UI chrome is changed by this increment. Stage44 remains the retained runnable App; stage45 is offscreen verification and stage46 is an unintegrated admission primitive. Persistent texture residency, callback/owner shutdown behavior, actual resource-invalidating call sites, drawable/color matching, UI input and final GPU App acceptance remain unmeasured.


## App lifecycle wiring and disabled display bridge (2026-10-24)

Stage47 wires the frame gate into the actual synchronous native App path. New/reloaded sessions advance epoch; camera, canvas layout and backing changes advance camera sequence; observed sprite-cache source invalidations advance resource generation. A rejected replacement restores the previous city/camera, not earlier identity counters. Every candidate first cancels older pending intent, prepares and validates the original scene, observes resource invalidations, creates a ticket from the prepared scene digest/revision, and consumes it immediately before installing the CPU image and candidate state. Nonvisual state changes and panel hiding cancel pending intent; application termination closes the gate. Normal native rendering remains CPU-only. No original event flags or save-game fields change.

`NativeSessionCanvas.logicalImageSize` decouples image fit and pointer/pan coordinates from NSImage ownership. The CPU image setter still supplies the same logical dimensions. Window/backing changes notify the lifecycle owner. This is preparation for a texture-backed city plane, not a completed GPU/overlay view composition. Construction paths and system-font text stay AppKit.

The independent `app/native_metal_display.hpp/.mm` only copies a completed BGRA8Unorm texture to a drawable. It has no sprite decoding, draw-list renderer or resource cache. The App owns the layer's placement and final admission callback. Its private worker acquires the drawable and encodes a same-sized GPU blit; GPU completion returns to main for ticket admission and presentation scheduling. Accepted submissions get exactly one main-thread completion; at most two may be outstanding. Nonaccepted Busy/Closed/Invalid/Unavailable calls produce no callback. Output/device/format/dimension mismatch, missing drawable, geometry change and shutdown do not publish. The source texture and drawable remain retained through command completion. No normal-path pixel readback or main-thread GPU wait is introduced.

Layer configuration uses BGRA8Unorm, framebufferOnly=NO for blits, two drawables, a finite drawable timeout, nearest scaling and an explicit sRGB colorspace candidate. It starts hidden. The source dimensions are logical art pixels, separate from the destination rectangle in view points. Scheduling via `present` is explicitly reported as Scheduled, not proof that a frame became visible. Actual color matching against DeviceRGB/NSImage, flipped coordinates, Retina composition and overlay ordering remain unmeasured. API behavior was checked against the installed macOS15.2 SDK headers and Apple references for [CAMetalLayer.nextDrawable](https://developer.apple.com/documentation/quartzcore/cametallayer/nextdrawable()) and [MTLDrawable.present](https://developer.apple.com/documentation/metal/mtldrawable/present()).

`scripts/native_metal_display.py` compiles independent Release/UBSan tests. The restricted execution context exposed no Metal device and correctly reported SKIP after21 canvas checks. Running the exact same binaries through normal host execution succeeded in both modes: **90/90** authored checks, including **21/21** logical canvas/letterbox/layout/backing invalidation cases and **12/12** authored offscreen copy pixels. Seven accepted submissions exercise drawable failure/current CPU fallback, success with caller-released source, duplicate ticket publication, two-request Busy behavior, resize invalidation, shutdown cancellation and wrong drawable dimensions. The test drawable owns a real Metal texture but does not present a window. No GUI, original data or renderer performance claim follows from these checks. Ten compiler-derived source dependencies, two objects and each test binary are bound locally, including the original SKIP and successful host-run records.

A CPU candidate App compiles30 units, embeds124/124 matching source hashes and passes strict code-signature verification. It includes the separately completed UI chrome source at hash `11cc4568b2cfda183547c1f395fa68f8dbb98fe1674724313f345d8c441dfdaf`; this increment only reviewed that file, and did not write it or repeat its separate9/9 tests. Its visible top/side artwork checks remain pending. The candidate has not been launched and is not a new verified GUI delivery; the stage44 App remains preserved. `_nativeMetalDisplay` is never allocated by the current App, and no normal App caller submits a GPU texture.

Next integration must adapt the App's synchronous BOOL candidate callers into an explicit pending visual transaction, retain candidate/source/surface ownership, serialize state-changing commands/ticks while pending, and keep camera-only supersession distinct from an uncommitted construction transaction. Only a current failed request may trigger CPU fallback. The renderer must remain in its independently owned directory; this display bridge is not a second sprite backend. Main-thread publication must not yield or run modal UI between admission and scheduling. Real drawable/presentation errors, visible output, Retina, input mapping, rollback and exit require final App acceptance after the persistent renderer is available.


## CPU candidate GUI acceptance after lifecycle wiring (2026-10-24)

Stage48 accepts the exact stage47 CPU candidate without rebuilding or changing implementation. All124/124 embedded source hashes still match,including the completed UI chrome source;30 compiled units and strict signature verification are retained. The App continues to use CPU rendering only. The display bridge is compiled but never allocated,and the separately implemented persistent renderer is not part of this package.

The native v5 New→mouse construction→operate→Save→new-process Continue workflow improves from0/1 attempted on this candidate to1/1 passed. Two eligible real SAV sources are selected through the normal UI (2/2). At Retina2×,1120×788 and1024×788-point windows,the top and side decorations pass2/2 visual checks:corners and edges remain intact,icons keep their aspect ratio,and system Chinese text remains readable. A2× map click selects the same built house at both viewport widths (2/2);camera panning retains state. These are scoped visual/input checks,not full original-interface pixel equivalence or all-monitor coverage.

Normal mouse construction creates roads,a house,a well and a hunting camp. Funds go2000→1922;an occupied-cell click refuses without charging. A fourth road later costs2. After resume and pause,the city reaches update4,population2,food5 andfunds1921 (one tax unit). A second paused observation remains unchanged. Same-process and new-process load/resave match the saved bytes2/2. The new process continues to update6,population3,food6 andfunds1921;tax remains one completed period,so loading does not pay again.

A controlled failure affects only a fresh owned test-data copy:temporarily withhold its general-art companion after a legal road preview. The actual click refuses with no charge,object,tick,dirty-state or checkpoint change. The full canvas and overlays match2,023,680/2,023,680 pixels;before/after saved bytes match1/1. Restore the exact companion bytes and the same construction succeeds1/1. All12/12 source inputs remain unchanged and12/12 copied inputs finish restored. Screenshots,save files,hashes and detailed action receipts remain local outside the repository.

Unsaved Cmd+Q→Cancel retains the city1/1;subsequent save and Cmd+Q succeeds. Both exact test processes exit0 (2/2),with no remaining target windows or direct children. An initial keyboard attempt was stopped before sending events by the automation's foreground check;after verifying the same PID/window,the normal action succeeded. No permission change,Dock operation or original-game launch was used. The desktop is released. Ten older App packages are preserved.

This acceptance does not exercise the pending GPU backend,CAMetalLayer color/presentation,asynchronous visual transactions,another physical backing scale,or movie playback. Earlier Release/UBSan display checks remain90/90 per mode and were not rerun without source changes. Strict original-city simulation remains the retained0/6 event-gate limitation;this native v5 regression neither fills that gate nor changes saved rules.


## Injected callback-flow and weak-owner acceptance (2026-10-24)

Stage49 adds `scene_frame_flow.hpp`,a pure callback-routing reducer over the existing FrameGate. It carries the exact request ticket and one phase:GPU,Display,CPU or Finished. Every result must echo that ticket;all five key fields,the request serial and both dimensions are checked before advancing. Unexpected phases and mismatched echoes cannot publish or start fallback. The reducer owns no renderer,queues,App pointer,city,assets or resources. The App adapter must assign the returned gate and flow together on main,and use the resulting action to perform its own work.

A current GPU Ready result advances to display submission without consuming the ticket. GPU failure or a nonaccepted Busy/Unavailable/Unsupported result can start one CPU fallback only while the ticket is current. Current display failure (including an unavailable/timeout outcome) can likewise start CPU fallback. CPU completion rechecks and consumes the ticket immediately before publication;reload,camera or resource changes during CPU work make it stale. Wrong-size CPU output,CPU failure and accepted cancellation terminate the current intent and retain the old external city/frame. A DisplayAdmit signal is the display bridge's final admission callback after copy completion;it consumes immediately before the caller atomically installs the candidate. A later Scheduled signal is observation only and cannot commit,retry or prove user-visible output. No modal UI or asynchronous gap is allowed between admission and publication/scheduling.

The isolated Objective-C++ test owner uses real ARC weak references,immutable authored candidate/frame tokens,and controllable fake render/display/CPU queues. There is no second renderer and no App window. Tests explicitly choose the completion order. They check same-source reload with reused revision/digest,failed replacement retaining the newer epoch,rapid camera changes,resource/geometry invalidation,duplicate callbacks,wrong echoed tickets and dimensions,CPU failure,accepted cancellation,nonaccepted submission and two occupied GPU slots. A GPU and a CPU completion may both remain pending while the owner closes or is destroyed;both delivery orders release every candidate/frame/request exactly once without keeping the owner alive. A separate real dispatch-queue test marshals the callback to main;another destroys the owner after the backend enqueues that main callback but before it runs.

`scripts/scene_frame_flow.py --mode release --output-dir /tmp/emperor-flow-release` and `--mode undefined` each pass **577/577** authored assertions,including **6/6** three-result orders and **4/4** close/destruction and GPU/CPU delivery combinations. These denominators describe the new callback chain,not additional original-data or GUI coverage. Existing stage46 gate assertions309,892/309,892 and stage47 display assertions90/90 per mode are retained without repeating unchanged tests. The stage47 display tests already exercise the real bridge's two-slot limit,nil drawable,geometry change and shutdown;the new fake timeout outcome does not measure a real CAMetalLayer timeout. Queue capacity,total memory and render throughput remain integration responsibilities.

The persistent renderer header is compatible:it accepts shared immutable DrawList plus Ticket and returns a strongly owned Frame with BGRA8Unorm texture. Its callback runs on a private serial queue,so the actual App must capture a weak owner and dispatch the owned completion to main before applying this reducer. Startup self-test Busy is a nonaccepted result,not success. A ready Frame's texture supplies the device for the display bridge. No backend file is modified by this increment. The App's synchronous BOOL candidate callers still require explicit Pending/Installed/Failed handling,owned candidate/source/surface retention and command/tick serialization before this chain can be used there. The source-replacement and camera callers must also delay their success bookkeeping until final publication.

No current App source,save rule or production build manifest changes. The already GUI-accepted CPU package still matches124/124 sources,with GPU disabled;stage48 remains its acceptance. The new reducer is not yet called by that App,so its test owner must not be presented as proof of the real App's asynchronous weak-owner/fallback chain. No assets,original game or GUI are used in these tests. Source/test-binary bindings and the unchanged-package check remain local.


## Actual App Metal integration and display color (2026-10-24)

Stage50 connects the owned draw list, persistent renderer and display bridge to the actual native App. GPU rendering remains an explicit process-local `EMPEROR_NATIVE_METAL=1` test option; the default remains CPU. The accepted local bundle is `<local-task-output>/stage50/candidate-6/EmperorApp.app`. Its130/130 embedded source hashes match31 compiled units and strict signing succeeds. The stage44 README CPU entry and all intermediate packages are preserved. This section supersedes the earlier statements that the frame reducer and display bridge were not called by the App; it does not upgrade their earlier fake/offscreen tests into GUI evidence.

`native_visual_transaction.hpp` retains the candidate city, source, surface, camera, immutable draw list, flow/ticket and eventual image/frame. Backend callbacks carry those owned values and a weak App owner onto main. The candidate only replaces the live city at current-ticket publication. Current GPU/display failure may start one CPU fallback; that result rechecks and consumes the same ticket. Closing invalidates weak ownership/gates and shuts down the backend. Pending state-changing inputs use a bounded FIFO of64; a new click cannot overtake queued commands. Placement intents rebase to the next accepted revision, while demolition selection identity is not rewritten. Ticks wait while visual/command work is pending. Save, source replacement and Quit flush already accepted intents through the CPU reference path before opening modal UI. Thus cancelling Quit cannot lose the preceding clicks or debit them twice. The older direct reload uses the shared install/timer path, not a separate fixed one-second timer.

The original failure counters, including the object layer, participate in resource readiness. Deferred preparation still validates every required resource and constructs the same sorted integer draw list, but performs no CPU sprite blending. A deferred placeholder is never accepted as a finished CPU image. Only a current fallback rasterizes its strongly owned list. CPU projection, resource checks and diagnostic-background work remain on main; simulation is not moved to a worker. Normal Metal frames perform no CPU readback, GPU wait or duplicate CPU sprite rasterization. The backend remains the frozen seven-file implementation supplied by Opus; this stage does not change it or add a second renderer.

Color testing rejected two misleading intermediate successes. The original DeviceRGB CPU versus sRGB Metal window differed by up to64 channel units. Removing the layer colorspace reduced one unlayered-city screenshot to at most1, but that was not a stable contract: an authored probe with layer-backed CPU images showed saturated opaque and alpha patches differing by up to118 on the nil-colorspace path. Because fully opaque saturated patches also failed, alpha blending alone could not explain it. The native-city CGImage and CAMetalLayer now both explicitly declare sRGB; shader math, BGRA8Unorm texture format, nearest sampling and two-pass premultiplied composition are unchanged. Legacy image-conversion callers retain their prior DeviceRGB default. No claim is made that these asset bytes contain an original embedded color profile.

The final authored gray/saturation/alpha comparison covers96 patches and24,576/24,576 sampled physical pixels within1 channel unit. The wrong nil-colorspace control still reaches118. Final candidate6 actual windows are independently identified by executable/PID/window ID and captured locally. CPU and Metal use the same loaded checkpoint, camera81,56,scale1 and hidden water overlay. At1120×788 points on Retina2, the physical canvas crop `(16,164,1648,1404)` covers2,023,680/2,023,680 pixels within1;1,469,828 differ by exactly1. A separate same-city comparison after Metal publication followed by modal CPU fallback is exact for2,023,680/2,023,680 pixels. Screenshot hashes, capture timestamps, window bounds, crop coordinates and exact binary/manifest bindings remain local. Small channel differences are reported as measured tolerances, not asserted to be a particular dithering implementation or inferred2×2 pattern. Other displays,HDR and physical backing scales are unmeasured.

Release and UBSan each pass43/43 actual-App-method checks with injected GPU completion and image failure,91/91 display bridge checks, and4,138/4,138 shared CGImage conversion assertions. These are not GUI tests. Deferred preparation/replay preserves20/20 original-source views per mode,including clipped/scaled terrain,buildings,figures and11 overlay draws; both prototype Metal composition paths match7,155,270/7,155,270 pixels each.20/20 retained snapshots survive cache eviction and140/140 source inputs remain read-only. The App-method tests bind125 source dependencies, draw-list tests53 and display tests10. The frozen persistent backend's prior803/803 Release/UBSan checks remain separately attributed; it was not rerun without a backend change.

Final-package GUI acceptance is a concrete loop: load the existing native v5 city, click a legal road and debit1921→1919 once, resume update4→6 with population2→3, pause unchanged, save, quit and continue in a new process. The immediate resave is byte-exact; resuming to update8 raises population3→4 and adds exactly3 tax, yielding1922. A delayed-render run posts three independently previewed legal road clicks followed immediately by Cmd+Q: all3/3 roads commit in input order, funds1921→1915, and the Quit dialog sees zero queued commands. Cancel retains the city; its saved bytes match an independently loaded CPU reference. Three checkpoint-equality pairs pass3/3. All four final-package processes exit0 and leave no target window or direct child. The desktop is released.

The preceding candidate5 GUI checks additionally cover building a second house,2× zoom/narrow-window picking,pan,an injected backend completion failure with one CPU debit,subsequent GPU recovery and save/new-process continuation. Its implementation differs from final6 only in display color declaration and associated test assertions; it remains explicitly separate evidence. Final6 repeats the color-sensitive post-GPU fallback and main save/continue loop. Actual CPU-image-allocation failure and callback races are injected in App-method tests, not claimed as GUI coverage. Real device loss, a real drawable timeout and movie Cmd+Q are not induced/retested here.

Final-package warm measurements use Apple M1,16GB,macOS26.5.2,seven native objects,816×620 logical pixels,scale1/2 and six zoom pairs.12/12 frames report zero CPU sprite draws and zero texture uploads; cache hits are38/82. Median main preparation is13.4245ms, GPU encoding0.596ms, GPU execution0.5035ms, backend1.6835ms, and App admission15.9895ms (range14.763–17.403). Admission is not display scanout. Pinned frame allocations are9,130,328–11,500,184 bytes; six RSS observations span297,600–300,000KiB. This short interaction-driven sample is neither an FPS benchmark nor a memory-leak endurance test. The original duplicate full CPU raster has been removed; there is no unmeasured broad speedup claim. Main preparation is the next measured performance cost.

The full local binding ledger is `stage50/source-GUI-test-bindings.json`; it links all final source hashes, eight test binaries/records, seven backend files, GUI logs and local capture hashes. Original App inputs12/12 and test copies12/12 are unchanged. Save rules, UI layout, the system-font choice and strict original simulation remain unchanged; the latter still refuses0/6 at the event UI gate. No original game, forbidden code analysis, asset upload, commit or push is involved. Original-layout proportions and control positions remain a separate next task, not a claim implied by this GPU milestone.


## Original interface geometry and native controls (2026-10-24)

Stage51 restores measured main-window proportions while retaining the separate native v1–v5 rules. At a1024×768 logical client size,the original reference has a798×40 top band,a226×768 right column,and a798×720 map starting at(0,40);the original lower border is8 high. The former1024×760 App had a48-high top,288-wide sidebar,and visible map approximately(7.5,90.5,720.5,547),including letterboxing. Primary region agreement therefore improves0/3→3/3;this denominator covers the top,side and map,not all original interface behavior.

The evidence combines an existing local original screenshot independently measured at2physical pixels per logical unit with original interface records1221(798×40),1222(798×8),1223(226×458),1224(226×310). A separately collected original-game screenshot's local template/edge matches corroborate their placement and11 category slots atx804,y38+38×row,width46,height38. Original crop boundaries have approximately±2physical-pixel uncertainty. Only numerical measurements and aggregate results are recorded here. Original screenshots,decoded pixels and detailed hashes remain in local task evidence;they were not sent to remote OpenCode or uploaded.

`native_game_layout.hpp` defines point-space rectangles independent of Retina. The App now uses those four original decorations and11 category images;the existing housing,food,water and road categories occupy4 available slots,while7 unimplemented categories are dimmed and disabled. Unverified categories have generic unavailable labels instead of invented original meanings. All new text uses macOS system fonts and normal fallback. Data-browser tabs and full diagnostic counters move to the Development menu,while the home screen retains New,Continue,Return andQuit. Funds,population,food,rule version and pause state remain visible,as do action failures and build-cost previews. A hard-coded v5 note found during old-save acceptance was changed to refer to the actual session-version label.

The lower side region explicitly retains native operation controls:pause/resume,speed,water/production,demolition,zoom andsave/continue. It is not a reconstruction of the original radar or advisors. Category expansion semantics,precise original details layout,and all individual original button meanings remain unverified. These unsupported areas are not counted as completed layout fidelity. This is a first measurable layout correction,not a claim of pixel-identical original UI or original gameplay.

Resize now changes logical camera width/height to the actual canvas bounds instead of fitting the previous fixed image into a larger or smaller rectangle. At1024×768 and1120×768 clients,the actual map views are798×720 and894×720 respectively. The accepted-command flush,FrameKey invalidation and CPU fallback remain in place before geometry changes;simulation/save rules and the frozen persistent Metal backend do not change. Source reuse and old-version handling continue through the existing installation path.

Final candidate3 binds131/131 source hashes and31 compiled units,with strict signature verification. Release andUBSan each pass1,021/1,021 authored layout assertions over25 sizes,including reference rectangles,11 category slots,out-of-range input and1×/2× coordinate scaling. Actual-App method regressions each pass43/43 with126 bound dependencies and injected GPU/image failure. These are non-GUI tests. Unchanged broader rendering and simulation suites are retained,not rerun or counted as new original-data progress.

The exact final package runs as two independently identified real App processes,one CPU andone opt-in Metal,on the existing Apple M1/Retina2 display. Normal category/mouse actions build aroad andhouse,costing1921→1919→1904;repeating the occupied road does not charge and shows refusal. A click on a disabled category does not change the city. At2× map zoom,clicks select the same house across narrow,wide andrestored windows3/3 on each renderer,6/6 total. Cancelled unsaved Cmd+Q retains the city. Resume advances update4→6,population2→3;pause remains unchanged. New-process Continue preserves the saved state byte-for-byte and advances to update8,population4,funds1907 with exactly3 additional tax. The old v1 file still explicitly reports no food consumption or taxation and resaves identically. These two checkpoint equality pairs pass2/2. Both final processes exit0,with no remaining target window or direct child;the desktop is released. A brief host disconnection was resolved by reidentifying the existing Metal PID,not launching a duplicate.

Final CPU andMetal screenshots use the same checkpoint,camera81,56,scale1 and hidden water overlay. The physical canvas crop(0,136,1596,1576) contains2,298,240 pixels. All2,298,217 fully opaque pixels differ by at most1 channel unit;23 pixels intersect the rounded window clipping edge. Raw unassociated-alpha RGB has3 edge pixels differing by2,while alpha matches and all2,298,240 premultiplied comparisons stay within1. These are reported tolerances,not zero differences or a claimed cause for display rounding. Exact AX canvas bounds match the reference;AX button cells are inset6×4 from their46×38 visual slots,so the smaller accessibility rectangles are not mistaken for missing layout pixels. Other physical backing scales,HDR and other monitors remain unmeasured.

The accepted bundle is `<local-task-output>/stage51/candidate-3/EmperorApp.app`;the adjacent `Launch-CPU.command` and `Launch-Metal.command` select the unchanged default/opt-in rendering policies and accept `--data-root`. The local `stage51/source-GUI-test-bindings.json` binds the final sources,test binaries,GUI action receipts,capture hashes,geometry andsave checks. Original inputs12/12 and test copies12/12 remain unchanged;all older packages and user files are preserved. Full original simulation still has the retained0/6 event-gate refusal. Movie Cmd+Q,long-duration performance,original radar/advisors and full expanded-category fidelity were not retested or implemented in this layout increment. No original-game launch,asset upload,commit orpush occurred.


## Measured building selector and two-step placement (2026-10-24)

Stage52 narrows the next fidelity increment to the four already supported native categories. Existing local original-game screenshots and recorded UI actions establish a three-column,two-row selector at reference coordinates(856+54×column,318+54×row),with54×53 visual slots in a1024×768 client. Original records1491(housing) and1551(well) occupy the first slot;1512(food/hunting) occupies the last. Normal/pressed image matches and recorded category→button→placement actions corroborate these three associations;edge placement is uncertain by approximately1 logical point. Seven existing screenshots were inspected locally,without starting the original game or sending captures to a remote model. This raises measured selector geometry0/1→1/1 and known building-icon/slot associations3/3,not full original menu behavior.

Clicking a category now opens its selector and cancels the previous construction tool. A separate building click enables placement;selection itself never debits funds. Esc/right-click returns to browse while retaining the category. The detail region shows the actual model price,footprint and native service requirements,or the inspected native object. Housing,well and hunting use their original external images;road,browse and demolition remain clearly native system-font controls within the measured grid. All18/18 requested external UI records load on the tested data source. Existing main-region geometry remains unchanged. Precise radar placement and original advisor/detail semantics are still unproved,so no minimap or new unknown-region occupancy is introduced. Seven unsupported categories remain disabled.

Production changes are confined to the layout header,AppKit building button,and category/tool/detail wiring. Existing atomic construction,save rules,simulation and CPU/Metal renderer contracts are unchanged. Release andUBSan each pass1,102/1,102 authored layout checks over25 dimensions and43/43 actual-App-method checks with injected GPU/image failures. These are non-GUI checks;unchanged larger simulation/backend suites are retained rather than counted again. The independently owned Metal backend remains unchanged7/7.

Candidate1 real CPU andMetal windows verify four categories each:opening the category leaves browse active,a separate tool selection shows price/conditions,and cancellation retains the category without charging8/8. A selection-only save is byte-identical to its input1/1. Actual CPU mouse construction adds aroad,house,well andhunting camp4/4,costing1921→1919→1904→1879→1847;an occupied placement refuses without charging. The first attempted well-preview fixtures correctly reject their terrain before any click or debit. A readonly check of the normally saved current city identifies alegal cell,and its normal GUI preview/build then succeeds;the failed fixture receipts remain preserved. This is not a repaired App defect or a forged source state.

At Retina2 and2× map zoom,the same existing house is selected in1024-wide and1120-wide windows on both renderers4/4. Cancelled unsaved Quit retains the city;pause remains stable1/1. The CPU process resumes update4→6,population2→3,funds1847 and saves. Anew Metal process reads and immediately resaves identical bytes,then resumes to update8,population4,funds1850 with exactly3 further tax. Legacy v1 retains its disabled food/water categories and old rules and resaves identically. Selection-only,legacy andcross-process checkpoint equality pairs pass3/3. Both main acceptance processes exit0.

Same-state actual-window CPU/Metal canvas comparison covers2,298,240 physical pixels. All2,298,217 opaque pixels differ by at most1 channel unit;all2,298,240 premultiplied comparisons also remain within1 with equal alpha. Raw unassociated RGB has3 clipped-edge pixels at2,so exact equality is not claimed. AX cells are inset6×4 within54×53 visual slots;the actual map remains(0,40,798,720). Evidence is limited to one Apple M1 Retina2 display. Other displays,HDR,movie Cmd+Q andlong performance runs are not repeated in this UI increment.

The delivered bundle is the candidate2 rebuild under the local stage52 evidence directory,with131/131 bound source hashes,31 compiled units andstrict signature verification. It differs from the fully exercised candidate1 only in README launcher-version wording andthe resulting resource signature:all2,289,984 executable bytes before the signature are identical,and the before-signing binary hashes agree. The final signed binary has its own separately bound hash. Final CPU andMetal bundle smoke2/2 repeats normal loading,four-category selection/cancellation,original selector geometry andsaving/exiting;both additional saved files are byte-identical to the input2/2. Final-window opaque andpremultiplied comparisons remain within1 channel unit. All four acceptance/smoke processes exit0,and readonly process/window checks find no remaining target or direct child. The desktop is released. These final checks andbinary/source comparisons are separately recorded in stage52/source-GUI-test-bindings.json. CPU stays default andthe adjacent Metal launcher remains explicit opt-in. All prior bundles are preserved. Original inputs12/12 andcopies12/12 remain unchanged. Full original simulation retains its0/6 event-gate refusal. No original game,forbidden code analysis,asset upload,commit orpush is involved.


## Live native minimap at the measured radar location (2026-10-24)

Stage53 resolves the previous location blocker with existing local evidence. Comparing five original screenshots against the original static lower-sidebar image isolates a111×111 content region at(853,542) in the1024×768 reference,approximately±1 point. A readonly parsed tutorial SAV supplies6,384 active cells. Its water-bit outline corroborates this region in four already captured tutorial frames when projected along the main camera axes:correlation0.65–0.66,versus approximately0.08 for direct row/column placement. This is location/content evidence,not an original-radar pixel match or a recovered palette/rendering contract. No original game is started,no original executable analysis is performed,and all image processing stays local. Raw captures,per-cell data and hashes remain outside Git.

`native_minimap.hpp` builds an independently coloured overview from the validated active terrain crop. Off-map cells remain transparent. Water,road,building-related,rock andtree primitive annotations select clearly stated native colours;other combinations use a neutral land colour without inferring gameplay. Coordinates use u=x−y,v=x+y and the envelope of every actual on-map cell,including cells outside an idealized diamond. No screenshot pixels,original palette or third-party renderer are copied. Five supported map dimensions are tested independently. Malformed crops,empty maps and raster sizes outside16..512 refuse. Production uses a222×222 raster in the111×111 logical view.

The App owns one overview per immutable source instance. Source replacement/reload releases the previous overview and rebuilds it;camera movement,zoom,window resizing andsimulation ticks do not regenerate terrain. Native road/building marks are separate cached paths,refreshed only when object identity,kind orposition changes;population orfund changes do not rebuild them. A clipped white frame derives from the successfully published main-camera rectangle. CPU andMetal share this AppKit view,with no scene readback orsecond renderer. Clicks use the inverse projection,clamp to the nearest actual source cell at transparent boundaries,and enter the existing camera/FrameKey transaction. Viewport publication follows the accepted main frame. Clicking the minimap never builds,charges oradvances time. Main-map gestures are cancelled before relocation.

The measured content rectangle is installed without changing the main798×720 viewport orselector. Explicitly native pause/service/save/demolition controls move around it;their positions andsemantics are not claimed to reproduce unverified original buttons. Advisors remain unavailable. System fonts,all existing gameplay,strict original update guards andENCITY versions are unchanged. Camera remains transient view state:reload initializes it through the prior source/first-object policy,and the minimap follows that resulting camera rather than claiming persisted navigation.

Release andUBSan each pass177,872/177,872 authored coordinate/boundary assertions overfive map dimensions,plus19,409/19,409 checks onone real112-side SAV coveringall6,384 active-cell roundtrips andreadonly state. Unset EMPEROR_GAMEDATA_ROOT produces successful SKIP. Layout checks pass1,128/1,128 per mode across25 window dimensions,and actual-App injected transaction regressions retain43/43 per mode. These are non-GUI assertions;the synthetic five-map checks are not five original-map passes. Detailed compiler-derived source/object/binary bindings are retained locally.

Final real CPU andopt-in Metal windows pass28/28 independently calculated camera/viewport checks,including four-corner pluscentre clicks10/10,zoom,main-map pan,and1024/1120-point width changes. The minimap AX rectangle is(853,542,111,111) onboth narrow windows. Same-state minimap captures are exact49,284/49,284 physical pixels;the main canvas retains2,298,217/2,298,217 opaque and2,298,240/2,298,240 premultiplied pixels within1 channel unit. Moving the camera changes the visible frame;adding alegal road changes15 minimap pixels. Thus this is a live overview,not a static screenshot.

Navigation-only save bytes equal the original native checkpoint1/1. CPU construction debits1921→1919,thenresume advances update4→6,population2→3;pause remains stable. New-process Metal load/resave is byte-identical1/1,thencontinues to update8,population4,funds1922 with exactly3 new tax. Reload's view rectangle follows the newly initialized camera. The terrain base is generated exactlyonce forone CPU source load,andtwice fortwo Metal source loads;all intervening camera,window,construction andtick updates reuse it. Both processes exit0 with no remaining target window ordirect child;the desktop is released. These GUI checks andcomplete source/test/capture bindings are recorded in `stage53/source-GUI-test-bindings.json`. The preserved stage52 bundle remains available. The new candidate compiles31 units,binds133/133 production source hashes andpasses strict signature verification. Original inputs12/12 andcopied inputs12/12 remain readonly. Full original simulation retains its0/6 event UI refusal;this navigation feature neither removes that gate norchanges native rules. Other physical displays/backing scales,HDR,movie Cmd+Q andendurance performance are not newly measured. No asset upload,commit orpush is performed.


## Larger native-city performance and frame-local resolution (2026-10-24)

Stage54 removes a measured filesystem-resolution bottleneck without changing native rules,ENCITY formats,strict original-update guards or painter ordering. The baseline is the preserved stage53 package. The test machine is a MacBookPro17,1,Apple M1,16GiB,macOS26.5.2(25F84),Retina2. Client size is1024×768 points;the logical map texture is798×720,displayed at1596×1440 physical pixels. Camera(67,24),1×/2× zoom,and the same original112-side source with6,384 active cells are fixed. The162- and576-object cities are independently constructed through valid native commands,including earned tax and paid construction. They are authored stress sessions over original data,not original-game city samples or a claim about thousands of residents. Many objects are outside the current viewport.

A measured warm frame originally spent approximately11.56ms resolving SG3 companion paths,despite decoded-pixel cache hits. Reusing the AppMapSurface alone did not remove this cost. SG3SpriteCache now holds a frame-local memo keyed by internal companion path and validated companion leaf. A frame with286 requests resolves its three dependencies3 times and reuses the resolved paths283 times. Every new frame clears this memo and repeats confined resource resolution and file-version validation;offsets,mirror handling and sprite decoding remain separate. Failed resolution is not cached. The metadata cap ismin(2048,pixel-entry-limit);the existing decoded cache retains its32MiB/2048 cap. Source changes,companion renaming/removal and escaping symlinks still refuse correctly. A bounded memo does not turn path checks into a security sandbox or eliminate filesystem races.

The following drag measurements use32 real mouse events per city. Values are milliseconds from OS dispatch to matching committed AX state,with linearly interpolated P50/P95/P99. They are not compositor scanout times or FPS. The initial Metal baseline overlapped a diagnostic build and is excluded;the clean baseline and final runs had no concurrent compilation. CPU performance was measured before the subsequent display-only Metal bridge change;the final default-CPU package separately passes the same construction/operating smoke.

| Package/route | Native objects | N | P50 | P95 | P99 |
|---|---:|---:|---:|---:|---:|
| Stage53 CPU | 162 | 32 | 22.61 | 27.75 | 27.82 |
| Stage53 CPU | 576 | 32 | 26.14 | 31.91 | 32.17 |
| Stage54 CPU | 162 | 32 | 15.78 | 18.48 | 19.20 |
| Stage54 CPU | 576 | 32 | 19.62 | 23.91 | 24.93 |
| Stage53 Metal | 162 | 32 | 21.12 | 25.88 | 26.88 |
| Stage53 Metal | 576 | 32 | 23.72 | 29.03 | 30.07 |
| Stage54 final Metal | 162 | 32 | 16.21 | 17.42 | 19.12 |
| Stage54 final Metal | 576 | 32 | 16.82 | 21.91 | 22.04 |

Metal is not a universal speedup:medium-city drag median remains slightly slower than CPU. Final Metal mouse zoom measures16.11/16.79/17.00ms for162 objects and16.03/20.60/23.34ms for576 objects (P50/P95/P99,N16 each). Actual mouse category actions have P95 approximately5.66/5.33ms. AXPress results are retained separately because NSButton accessibility animation adds approximately100ms;that delay is not attributed to sprite rendering. Small-sample P99 is descriptive,not a latency guarantee.

The first optimized Metal package exposed a zoom tail regression. Added display-stage timing localized the gap to CAMetalLayer.nextDrawable,not resource upload,GPU execution or a changed798×720 target. In a controlled same-binary,same-city32-event comparison,the old two-drawable pool had acquisition P95 18.17ms,versus0.78ms for three. Input-to-state P95 fell35.62→18.88ms. The default display pool therefore becomes3,while accepted display copies and renderer requests remain capped at2. FrameKey checks,weak owner,candidate admission,CPU fallback and transaction-bound presentation are unchanged;vsync is not disabled. The process-local EMPEROR_NATIVE_DRAWABLES=2 override preserves the old pool for diagnostics. One first-event outlier remains49.97ms end-to-end while instrumented preparation-through-publication took12.93ms;the extra input/observation latency is not localized further. Corresponding P99 is43.21→40.64ms,N32;this is not a claim that all stalls disappeared. One extra drawable has2,298,240 logical image bytes at this size;actual driver allocation is not measured separately.

Final large-city drag preparation has median7.96ms and GPU0.54ms. Warm CPU asset hits are22,022/22,022 across77 measured large-city frame preparations,with5,706,576 cached pixel bytes and resolution median0.206ms. The large drag subset has2,272 GPU sprite-cache hits and0 new sprite uploads;the medium subset has2 new uploads for newly exposed resources and2,270 hits. Zero sprite uploads is not zero transfer:the backend still uploads the logical background image each rendered frame (798×720×4=2,298,240bytes by implementation). No GPU readback is added. Backend texture accounting remains based onallocatedSize,64MiB/2048 cache entries and256MiB pinned/request;the independent backend remains7/7 files unchanged.

Each fixture runs16 timer updates. Medium population7→92 andlarge0→100 produce the same final food,funds andsave bytes on both renderers. Final Metal callback medians are16.87ms forfive medium population redraws and18.39ms fortwo large redraws;non-redraw medians0.66ms(N11) and2.08ms(N14). These are too few redraws to claim endurance. Ten RSS samples overapproximately24seconds per fixture range261.19–307.89MiB(medium Metal) and214.03–234.89MiB(large Metal);CPU ranges203.95–207.00 and206.94–221.02MiB. Endpoint decreases do not prove leak freedom. Minimap terrain generation is exactly3/3 source loads in the final Metal sequence,anddoes not repeat oncamera/tick updates. Population ticks still perform anO(N) overlay comparison andAppKit invalidation;that separate optimization is deferred.

Release andUBSan each pass117/117 authored resolver/cache assertions,120/120 original-resource render comparisons of505,920 pixels each,and43/43 actual-App transaction-method assertions with injected GPU/image failures. Those tests do not create game windows. Display bridge tests pass91/91 per mode,includingtwo accepted requests/third Busy,stale geometry,missing drawable,CPU fallback andshutdown completion. Actual-window comparisons show12/12 before/after canvas/minimap regions exact across cache anddisplay-pool changes. The same-run two/three-buffer comparison is exact2,298,240/2,298,240 canvas and49,284/49,284 minimap pixels. Across CPU/Metal,the medium main view satisfies the1-channel-unit criterion;the large view is2,260,960/2,298,240 within1,maximum2 in premultiplied output. This identical dense-scene difference already exists in stage53,so1-unit acceptance is1/2 views,not2/2. Each renderer's before/after pixels are exact. Different interaction-history captures are not substituted for the matching-workload comparison.

Final candidate2 normal GUI verifies New/source confirmation,road/house/well/hunter construction,invalid overlap without charge,pause stability,food/immigration/tax,demolition preview cancellation,confirmed demolition/rebuild,andunsaved Quit cancellation before aunique save. Normal Continue in another process reads an identical checkpoint,resaves unchanged,then advances update4→6,population2→3 andretains funds1891. Resize1120→1024 keeps minimap/main camera synchronized2/2. Twelve independently named checkpoint comparisons are byte-identical12/12,includingCPU/Metal medium/large sequences andnew-process continuation. All11 stage54 test App processes exit0;four movie decoder processes are absent. Final-package playing-movie Cmd+Q also passes1/1;see BINK.md. No forced movie-close failure is claimed.

The final App is stage54/candidate-2/EmperorApp.app under the local task evidence directory. It compiles31 units,binds133/133 production source hashes andpasses strict signature verification. The stage54 CPU/Metal launchers select it;CPU stays default. Source/test binaries,action receipts,local captures,measurement parameters andchecks are bound in stage54/source-GUI-test-bindings.json. Original assets12/12,copies12/12 andmovie1/1 are unchanged. All prior packages remain preserved. There is no asset upload,original-game launch,commit orpush. Strict original-city update remains0/6 at the event UI guard;advisors andunsupported original systems remain unavailable. This is measured native-playable-subset integration,not full original behavior compatibility or60FPS certification.


## Original city header values

The archived Chinese 1024×768 Qin capture shows live cash and population near
x=200 and x=300; separate Five Elements, zodiac head and animal text near x=380,
406 and 448; and the calendar in month / year / BCE order on the far right.
The ox head agrees with **369/369 opaque RGB5 pixels** at (406,14) of physical
record **1372** from `DATA/China_Interface.sg3`. All twelve original animal
heads (1363–1374) share group 210, `China_Interface_New_parts.BMP`, and 32×24
geometry. The manual/date example corroborates the existing year conversion at
260 BCE (金牛), not every era. The app continues to read its normal live treasury,
population and calendar values. It retains text labels rather than substituting
an unverified stack or person image; neither the original currency/player art
mapping nor exact Chinese CE date typography has been verified. No original
images or reference captures enter Git.
