# 立创采购skill更新规划

依据：2026年11月11日RoboLink凑单操作、用户本轮补充要求、现有lcsc-coupon-optimizer主文档及两份references、现有optimize_quantities.py。本文件是修改规划；本轮未直接重写skill或改脚本，也未修改购物车。

## 修改范围与顺序

| 优先级 | 文件 | 计划修改 |
|---|---|---|
| P0 | SKILL.md | 替换冲突旧规则，固定完整流程、优先级、交付和核验要求 |
| P0 | references/coupons.md | 改为券发现方法、资格规则及带日期品牌线索；明确月度免邮券 |
| P0 | references/lcsc-interaction-guide.md | 合并已有重复章节，按查询、修改、结算绑定、故障恢复组织接口 |
| P1 | references/purchase-preferences.md（新增） | 集中记录本用户采购偏好，区分长期默认和本项目排除项 |
| P1 | scripts/optimize_quantities.py | 修复金额、MOQ及数量枚举，支持硬需求占比与数量上限 |
| P2 | scripts/check_cart.py（视实现量决定） | 离线读取标准快照，检查门槛、分组、数量、指标及旧车保护 |

不新建另一个重叠的采购skill。easyeda-api、browser-use、mineru只作依赖，主skill说明何时加载，不复制它们的全文。

## 现有文档需要直接替换的内容

1. 「购物车中已有元件全部是硬需求不可删」改为：先区分用户锁定物料、可优化凑单料、明确要求不动的旧购物车。不得把历史凑单库存自动提升为硬需求，也不能阻止用户授权删除按钮等物料。
2. 「16.00～16.29基本满足就结束」改为：本用户默认16.00～16.09，21减20则21.00～21.09；不得未经说明放宽。达不到时换组合或明确报告缺口。
3. 删除「满9.9自动包邮」及「每单都要补到9.9」的泛化。只有用免邮券的首单需满足券后实付门槛；后续按绑定条件规划。
4. 删除「每日发券就代表个人每天可领」和「次日领第二张」。9.9券每客编每月一张；接口活动发放频率不等于用户领取额度。
5. 删除对所有免邮订单一概不能绑定的结论。区分满额免邮快递与运费券抵扣；保留最终绑定待支付后验证的边界。
6. 把「品牌券叠加3张」更正为最多5张；通用品类券与品牌券互斥，运费券另算。
7. 删除允许因省钱直接降低电气参数或改封装的默认许可。替代必须满足设计，不得仅凭型号、封装简称或尺寸更小认定可用。
8. 删除按钮、运放、三态缓冲器为默认优选凑单的建议；改为按用户实际用途排序。按钮目前明确不买。
9. 删除「参考价不随数量变化」「梯度绝不自动应用」等绝对说法。商品梯度和促销字段作候选预测，购物车lineMoney与结算预览作当次权威。
10. 把「所有API不受WAF拦」改成实测可用路径与失败回退，不保证永久可用。
11. 将价格排序和最小购买金额排序分开。sortNumber=1是单价升序，不是MOQ总金额排序；#searchListButton可能来自浏览器扩展，不能当站点必有的原生按钮。

## 约束和优化优先级

先满足不可违反的约束：

- 规格、脚位、封装和设计用途正确；真实有货，数量满足起购与倍数。
- 遵守用户明确排除项、锁定数量、预算和不动旧车的要求。
- 券真实持有或可领取，资格和有效期匹配；品牌ID、商品范围与互斥关系匹配。
- 券品牌总额在明确目标窗内；同一品牌不要拆到几单导致每单不足门槛。
- 一单最多5张品牌券；不能将通用减10券当第6张或第5张品牌券。

在可行方案中比较：

1. 满足硬需求及合理备损，优先可用券的等效品牌，同品类尽量集中品牌。
2. 比较实际现金支出，包含商品券、运费券、运费及绑定条件；不为多领一张券增加无关采购或额外邮费。
3. 在预算和精准门槛不破坏的前提下提高硬需求占比。
4. 同等效果优先3.3V/5V常用电源件、合用MOS、TVS及与本项目有关的备料；降低难用凑单品金额。
5. 减少SKU、过量数量及操作次数。不要为了0.01元或比率的极小改善无限搜索。

用户明确表示愿意花少量零钱取得有用备用料时，可按其偏好在等价方案中调整现金与效率的排序；报告取舍，不只优化一个数字。

## 本用户采购偏好

长期默认，最新用户要求优先：

- 不按BOM品牌锁定采购，无品牌偏好；满足设计且能用券更重要。
- 每个券品牌通常只承担1～2元实付，最多3元；16减15尽量只超过门槛几分钱。
- 提高硬需求型号金额占比，允许合理增加备货，但必须披露数量增长。
- 同品类优先集中到同品牌，减少重复凑单；不能因集中品牌牺牲规格。
- 只补缺少或有实际用途的料。已有大量普通阻容、100nF、10µF、普通LED、卧贴Type-C、1117，不用于凑单。
- 大主控及沁恒/ST/TI芯片优先淘宝；商城确有可验证的特别优惠时另算，普通双十一标签不足以证明划算。
- 凑单优先实用LDO（通常3.3V/5V）、合用MOS、保护件、同规格采样电阻、需要的晶体/连接器。运放、三态缓冲器不作为默认凑单。
- 使用9.9月度免邮券首单加绑定方案，保留6元运费券，除非用户另行改变要求。

项目或本次范围，不自动变成所有项目硬规则：

- RoboLink不买轻触按钮；韩下整组取消，USB-A可换品牌散买补免邮。
- 本板25mΩ/2512、12MHz、10µH、AC输入光耦、WS2812等是项目需求，不把具体C编号强制带入下个项目。
- 用户纠正彩灯为WS2812；不再按WS2802查料。

## 价格效率比的口径

价格效率比 = 硬需求型号及已验证等效备料的折后用券前行金额之和 / 全部商品折后用券前行金额之和。

- 用同一时间点、同一计价口径；不要分子用原价、分母用券后实付。
- 先计算当前基线，用户取消按钮等需求后，按新口径重算基线。
- 分别报告历史快照基线和操作开始的实时基线；降价造成的变化不能全部归为优化收益。
- 新增备货数量计入分子时明示这是采购型号占比，不是单板最低BOM成本。列出BOM数量、备损、追加库存，不靠无限加量美化指标。
- 异阻值、异容量、不同封装或不同负载电容晶体不能为提高指标随意改名为硬需求。
- 同规格兼容的低温漂25mΩ电阻可计入；需要重新验证电路的替代先单列。
- 不为比率100%换成更贵或纹波能力更差的电容；实际用途优先于数学美化。
- 最终同时报告硬需求金额、其他物料金额、效率比、商品实付及运费条件。

## 完整操作流程

### 起步与基线

1. 从项目约定路径定位BOM，不全盘扫描。已有CSV优先读取；需核对当前设计时按easyeda-api探测窗口及API签名，读取当前工程/BOM，不修改板。
2. 检查BOM内部冲突：标称值与料号、封装、NC项、单位。不能照着矛盾料号采购。
3. 将物料标为硬需求、可用库存/排除、淘宝另购、候选等效替代、纯凑单。
4. 查询购物车列表，定位要保护的旧车与目标新车。保存旧车商品编号、数量、包装倍数、勾选状态，不把账户其他订单拿来推导本次资格。
5. 计算效率比基线，记录当次价格时间。

### 发现券与选品牌

6. 先取券中心全量和账户未用券，建立品牌ID→可用券映射。过滤个人资格、品牌新人/学生条件、起止时间、现货限制、SKU/品类限制。
7. 对硬需求的规格型号按可用品牌搜索，不只查BOM原品牌。比较价格、MOQ、库存、封装及参数，保存有限候选集。
8. 优先以少数品牌覆盖同品类；散买USB-A可能比为连接器另开一个16元券组更省总支出，需一起比较。
9. 商品详情及厂家PDF核对关键替代，PDF走mineru；型号类似、同叫SOP-4均不足以判定兼容。

### 数量和凑单

10. 先给每个硬需求设置最低采购、备损与合理上限。允许新车中的历史纯凑单删除；锁定物料不得降到下限以下。
11. 先尝试硬需求数量组合；不足时再用同规格备用料、实用电源/保护/MOS、最后少量其他有用物料填差。
12. 用精确十进制按行取分后求和，目标16.00～16.09或实际券门槛+0.09。必要时使用数个互补价位，不能只按单价近似。
13. 无解则扩展少量相关候选或兼容品牌，明确搜索范围；有限搜索无解不等于全局无解。
14. 写入目标车后回读实际数量与lineMoney，按实时数据再优化，清理旧凑单项。

### 拆单与运费

15. 品牌券每单最多5张，按品牌整组分配；通用券独立分组。先做全局支出比较，不机械增加订单数。
16. 只让首单商品券后实付达到9.9；优先用缺少的硬需求散件补差，避免破坏已到16元的品牌金额。
17. 首单用唯一一张9.9券，选择可用快递并预留绑定时间。后续同地址、同快递，首单支付后且未开始取货前绑定。
18. 区分用券免邮与满额免邮快递；先核验接口标志及绑定窗口，未支付不能宣称已绑定或必然免邮。其他多人团订单不相关。

### 结算与交付

19. 逐组进入真实结算预览，核验具体选中的券、互斥、减免、配送方式、免邮门槛。系统自动优惠组合可能偷偷选6元券，必须检查。
20. 用户未授权则不提交、付款或操作历史订单。只配置购物车与分组。
21. 回读旧车数量/勾选保护，检查新车库存、起购、倍数、品牌金额与分组总额。自动价格变化单独标注，不能改数量恢复旧价格。
22. 输出简洁结果和详细项目清单：硬需求、逐品牌凑单、替代差异、效率前后、拆单与运费条件。明确已入车/预览验证/未实际绑定。
23. 保存紧凑无敏感信息证据，按依赖skill关闭本次临时浏览器接入、停止本次MinerU服务，不关闭用户原有窗口或清理别人的进程。

## 券发现接口

以下是2026-11-11在站点会话中实测的网页内部接口，不是保证稳定的公开API。每次使用先看响应结构；认证数据留在浏览器里。

```text
GET https://activity.szlcsc.com/activity/coupon?couponType=&sortColumn=&sortType=&searchValue=&searchCatalogStr=&searchBrandNameStr=&catalogId=
GET https://activity.szlcsc.com/member/couponList/page?currentPage=1&pageSize=60&isExpire=false&couponTypeList=&keywords=&couponUseStatus=no
GET https://activity.szlcsc.com/getCoupon/<活动券uuid>
```

- 券中心取 `result.couponModelVOListMap` 各分区数组。保留couponName、couponAmount、minOrderMoney、brandIds、brandNames、catalogIds、productCode、limitProductCodes、customerType、有效期、useChannel、isReceive等实际存在的字段。
- 我的券取 `result.pageVO.dataList`，分页读完再判断有几张；保留uuid、useBeginTime、useEndTime、couponType、isOrderActualMoney等。
- 活动券uuid用于领券；账户个人券uuid用于结算，不能混用。不得因活动显示可领就假定用户资格符合。
- brandIds可能多个ID，解析后精确匹配商品productGradePlateId。品牌显示名含糊时不要字符串猜配。
- 搜索结果couponAmount/couponThresholdMoney可能显示别的高门槛券，不取代账户券映射及结算验证。
- 发放频率、每日总量、个人领取次数、有效期是不同维度。月度每人1次须结合官方活动说明，不能只读grantTimeType。

## 品牌品类经验怎么记

在coupons.md保留带日期线索表，不写永久白名单。建议字段：brandId、准确品牌名、常见品类、已见券门槛/金额、是否品牌新人等条件、SKU排除、最后核验日期与证据层级。

| 品牌ID | 品牌 | 本次可用方向 | 2026-11-11证据 |
|---|---|---|---|
| 1250 | worldsemi | WS2812及相关内置IC彩灯/驱动 | 16减15，所选SKU结算核验 |
| 11602 | Coilank驰兴 | 功率电感、部分共模电感 | 16减15，所选SKU结算核验 |
| 12131 | Milliohm毫欧 | 采样电阻 | 16减15，所选SKU结算核验 |
| 12245 | GOODWORK固得沃克 | 肖特基、TVS及其他半导体 | 16减15，所选SKU结算核验 |
| 11853 | UMW友台 | MOS、ESD、低功耗LDO | 16减15，所选SKU结算核验 |
| 18279 | JIERR捷而瑞 | 铝电解、部分采样电阻 | 16减15，所选SKU结算核验 |
| 15783 | AOTE奥特 | 光耦、低功耗LDO、部分MOS | 16减15，所选SKU结算核验 |
| 12047 | HCI杭晶 | 晶振 | 16减15，所选SKU结算核验 |
| 11964 | DORABO地博 | 螺钉/插拔接线端子 | 16减15，所选SKU结算核验 |
| 14053 | hanxia韩下 | 连接器/按钮 | 本次见16减15，但按钮排除后取消该组 |
| 11955 | SHOU HAN首韩 | USB等连接器 | 本次见21减20；USB-A采用散买，不能沿用旧表16减15 |
| 11687 | XUNPU讯普 | USB等连接器 | 券中心见16减15，未完成本次下单验证 |
| 12165 | Yuandi元迪 | 连接器 | 券中心见16减15，未完成本次下单验证 |
| 12006 | UMaxconn友贸 | 连接器 | 券中心见16减15，不保证USB-A检索必有货 |

其他品牌按实时券中心发现，不把旧表MDD/合科泰等历史活动直接当当前资格。FOSAN与FOJAN、同音中文品牌均需用ID区别。某品牌有券不等于该品牌所有品类、所有促销SKU可用。

## 常用交互接口

```text
POST https://so.szlcsc.com/query/product
GET  https://cart-api.szlcsc.com/cart/group/list
GET  https://cart-api.szlcsc.com/cart/display?isInit=true&cartCode=<cartCode>
POST https://cart-api.szlcsc.com/cart/add/normal
POST https://cart-api.szlcsc.com/cart/update
GET  https://cart-api.szlcsc.com/cart/item/group/list?cartCode=<cartCode>
POST https://cart-api.szlcsc.com/cart/update/checked
POST https://cart-api.szlcsc.com/cart/item/group/move
```

- 搜索JSON沿用现有指南完整请求体；关键keyword、brandIdFilter、currentPage/pageSize、sortNumber、现货/折扣条件。保存正确生效条件及分页，不靠URL伪参数。
- 搜索数据在 `result.searchResult.productRecordList[]`。productVO提供productId、productCode、productGradePlateId、封装、库存、convesionRatio、minBuyNumber与价格梯度。促销价在同层priceDiscount.priceList，参数在paramLinkedMap。
- 加车JSON：`{"cartKeyStr":"0~<productId>~RMB~CN~<份数>","cartCode":"...","requestSource":"pc"}`。
- 改数量form：`cartKey=<shopCarMapKey>&productNumber=<份数>&cartCode=...`；数量不能设0删除。
- 勾选form：`ck=<shopCarId以~连接>&cartCode=...`。
- 移组form：`cartItemGroupId=<目标组ID>&shoppingCartIds=<shopCarId以逗号连接>`。
- cart/group/list是多个购物车；cart/item/group/list才是一个购物车中的订单分组，两者不要混淆。
- 开启分组后遍历 `shoppingCartVO.cartItemGroups[].rmbCnShoppingCart.currentlyProductList`；未开启时取shoppingCartVO.rmbCnShoppingCart；空分组安全处理。
- 实际件数=productNumber×convesionRatio。先确认字段单位；本次观察minBuyNumber按份，最低件数为minBuyNumber×convesionRatio；复杂数量仍对照页面/接口验证。
- productCode是C编号；productId是商品内部ID；shopCarId是购物车行ID；shopCarMapKey用于数量更新；cartCode是购物车；cartItemGroupId是组。单独列一个字段对照表。
- 新建/重命名/删除分组走已验证UI；创建、编辑接口若要收录写入参数，先抓真实请求，不能根据路径猜。商品删除目前仍用行内删除及确认弹窗。

## 结算与绑定接口

这些优先由UI产生请求，再从网络记录核对；不构造未知参数发起写操作。

```text
GET  https://order-api.szlcsc.com/member/perfect/new?orderPageType=
POST https://order-api.szlcsc.com/async/order/perfect/delivery/express/list
GET  https://order-api.szlcsc.com/async/order/perfect/source/carriage/calculate?...
GET  https://order-api.szlcsc.com/async/select/wait/bind/order/count?...
GET  https://order-api.szlcsc.com/async/select/wait/bind/order/list?...
```

- 配送返回deliveryExpressList；查看expressCode、fullAmountFreeExpressVO及expressCalculteVO里的freightMoney/discountFreightMoney/actualFreightMoney。三者区别原运费、运费优惠、实际邮费。
- `fullAmountFreeExpressVO.isFullAmountFreeSwitch`区分满额免邮快递。用券抵9元且该字段null时，不按满额免邮规则误拦绑定。
- 绑定响应有allowBindOrderList、unAllowBindOrderList；逐订单读notAllowBindReason、isFullAmountFreeOrder、快递和取货状态。不可将无关多人团订单的原因套给新普通订单。
- 绑定列表参数用实际页面请求：包含isFromRecommend、customerContactUuid、freightPaymentOnArrive、jsFreightPaymentOnArrive、expressCode、jsExpressCode、activityType、receiveAddressRecordUuid、deliverType、isBookOrBrokage；只在浏览器中使用，不把个人ID和地址写入skill。
- 接口字段和前端守卫是诊断证据，不能保证后端最终绑定一定成功；未付款明确标注未验证。

## 商品详情和已购记录

- 商品页实际以搜索发现的productId/URL访问，不拼 `C编号.html`。
- `window.__NEXT_DATA__.props.pageProps.webData`可读paramList、productRecord、pdfFileDetailVO.fileUrl；下载PDF后由mineru读关键页，复用已有定位。
- `GET https://order-api.szlcsc.com/member/oftenbuy/list?currentPage=1&pageSize=100&sortField=time&sortType=desc&orderTimeBegin=<日期>&orderTimeEnd=<今天>`可查常购物料作库存线索；买过不等于现在还有库存，未买过也不等于没有，不能擅删硬需求。该接口本次未完整用于库存审计，不写为已完成验证。

## 优化脚本的具体升级

现脚本只按金额排序，未实现本次新指标；存在浮点金额、未逐行取分、缺数量上限、枚举起点未对齐倍数、搜索剪枝可能漏解等问题。计划：

- 金额用Decimal或更细精度整数单价，每条商品按商城规则取分，再相加；保留实际lineMoney校准接口。
- 输入增加productCode、role、min_qty、qty_multiple、min_required_qty、max_qty、price_timestamp；换品牌/规格不能静默改变硬需求角色。
- 数量起点向上对齐倍数；区分锁定数量和可调整数量；禁止生成MOQ以下组合。
- 候选可带价格梯度和促销，但将计算价标为预测，购物车回读覆盖预测。
- 同时输出总额、券后额、硬需求金额、效率比、额外数量和SKU数。先过滤门槛/预算，后按效率、实用性与数量上限排序。
- 用基于金额上下界的剪枝代替静默截取每项前20个数量；输出搜索范围、是否穷尽，不谎称全局最优。
- 至少测试：16元上下边界、每行四舍五入与合计差异、minBuyNumber>1、数量倍数对齐、空可选项、锁定下限、库存/数量上限、价格变化、品牌拆单不足、通用券互斥。

## 工具使用与操作效率

- 浏览器登录态API用于搜索/查券/数量/分组等批量结构化工作；UI用于新建车、删除确认、结算预览和绑定窗口。没有抓到写请求前不猜参数。
- 每次工具调用先确认当前URL；重连Welcome页、页面刷新或导航会丢window变量。候选和操作状态要保存为紧凑JSON，不能依赖几小时前的window函数。
- 独立只读请求可小批并行；加车、改数、移组等依赖写操作串行，写后回读。超时先判断是否已执行，不盲目重复。
- 只输出筛选后的候选和汇总；不把券中心几MB全量、完整脚本、收货地址和电话打进上下文。
- UI有多个相同文案时定位当前可见tabpanel或具体商品行。点击后等待请求和状态变化再读金额，避免把异步旧值当新结果。
- 默认正常等待和原生locator。只有定位明确且验证事件/遮挡问题时局部回退DOM click，不把force或固定等待当通用修复。
- 页面私有接口均留验证日期和请求来源；变化时更新原章节，删除冲突内容，不再无限追加“补充”。

## 实施验收标准

- SKILL.md只保留主流程、优先级、关键硬约束与references入口，建议约150～220行；不塞全量接口和本次商品明细。
- 参考文档没有3券/5券、无条件包邮、日领/月领、所有免邮不能绑定等冲突表述。
- 以本次真实快照回放：九品牌均16.00～16.08，效率比可复算，单张月度免邮券方案成立；报告明确未实际提交或绑定。
- 新脚本真实运行测试后才纳入默认流程；不复制项目临时脚本、不在尚未实现时宣传已有该能力。
- 不提交、付款、联系他人或更改用户其他订单；skill更新与购物车操作分开授权范围。
