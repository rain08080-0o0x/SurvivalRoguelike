/**
 * @file SceneNaraku.Rules.cpp
 * @brief アイテム、装備、能力値、地形判定、釣り、および座標変換を実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"
#include "NarakuRelicCatalog.h"

using namespace SceneNarakuImplementation;

const NarakuRelics::Catalog& NarakuRelics::GameCatalog()
{
    static const Catalog catalog = [] {
        Catalog loaded = Defaults();
        Read(ResolveRuntimeAssetPath(AssetPath), loaded);
        return loaded;
    }();
    return catalog;
}

// Relic_Type_Nameを取得する。
const char* SceneNaraku::GetRelicTypeName(RelicType type) const
{
    // (type) に応じて RelicType::ArmamentUpgrade と RelicType::WeaponUpgrade と RelicType::ArmorUpgrade と RelicType::Offensive と RelicType::Survival などの処理を振り分ける。
    switch (type)
    {
    case RelicType::ArmamentUpgrade: return u8"武具強化遺物";
    case RelicType::WeaponUpgrade: return u8"武器強化遺物";
    case RelicType::ArmorUpgrade: return u8"装備強化遺物";
    case RelicType::Offensive: return u8"攻撃的遺物";
    case RelicType::Survival: return u8"生存的遺物";
    case RelicType::CashLow: return u8"換金用遺物（低）";
    case RelicType::CashHigh: return u8"換金用遺物（高）";
    case RelicType::MentalRecovery: return u8"精神力回復遺物";
    case RelicType::Unique: return u8"欲望の揺籃";
    default: return u8"不明な遺物";
    }
}

// Relic_Display_Nameを取得する。
const char* SceneNaraku::GetRelicDisplayName(const RelicItem& item) const
{
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t index = static_cast<std::size_t>(item.type);

    if (index >= m_identifiedRelics.size() || !m_identifiedRelics[index])
        return u8"未鑑定の遺物";
    if ((item.type == RelicType::CashLow || item.type == RelicType::CashHigh) &&
        !item.name.empty() && item.name.compare(1, sizeof(u8"級旧器・") - 1, u8"級旧器・") == 0)
        return item.name.c_str();
    if (const auto* entry = NarakuRelics::Find(NarakuRelics::GameCatalog(), item.name))
        return entry->name;
    return GetRelicTypeName(item.type);
}

// Relic_Weightを取得する。
float SceneNaraku::GetRelicWeight(RelicType type) const
{
    // (type) に応じて RelicType::ArmamentUpgrade と RelicType::WeaponUpgrade と RelicType::ArmorUpgrade と RelicType::Offensive と RelicType::Survival などの処理を振り分ける。
    switch (type)
    {
    case RelicType::ArmamentUpgrade:
    case RelicType::WeaponUpgrade:
    case RelicType::ArmorUpgrade: return 5.0f;
    case RelicType::Offensive: return 8.0f;
    case RelicType::Survival: return 3.0f;
    case RelicType::CashLow: return 2.0f;
    case RelicType::CashHigh: return 10.0f;
    case RelicType::MentalRecovery: return 2.0f;
    case RelicType::Unique: return 100.0f;
    default: return 0.0f;
    }
}

// Relic Sell 値を取得する。
int SceneNaraku::GetRelicSellValue(RelicType type) const
{
    // (type) に応じて RelicType::ArmamentUpgrade と RelicType::WeaponUpgrade と RelicType::ArmorUpgrade と RelicType::Offensive と RelicType::Survival などの処理を振り分ける。
    switch (type)
    {
    case RelicType::ArmamentUpgrade: return 60;
    case RelicType::WeaponUpgrade:
    case RelicType::ArmorUpgrade: return 70;
    case RelicType::Offensive: return 0;
    case RelicType::Survival: return 60;
    case RelicType::CashLow: return 5;
    case RelicType::CashHigh: return 60;
    case RelicType::MentalRecovery: return 5;
    case RelicType::Unique: return 0;
    default: return 0;
    }
}

// Relicを作成する。
SceneNaraku::RelicItem SceneNaraku::CreateRelic(RelicType type, const std::string& sourceName)
{
    // item は アイテムを保持し、処理結果として呼び出し元へ返す。
    RelicItem item;
    item.name = type == RelicType::Unique ? u8"欲望の揺籃" : sourceName;
    item.type = type;
    item.weight = GetRelicWeight(type);
    item.value = GetRelicSellValue(type);
    item.acquisitionOrder = m_nextRelicAcquisitionOrder++;

    if (type == RelicType::Offensive)
    {
        item.maxUses = RandomInt(15, 20);
        item.remainingUses = item.maxUses;
    }

    return item;
}

// Random_Relicを作成する。
SceneNaraku::RelicItem SceneNaraku::CreateRandomRelic(const std::string& sourceName)
{
    // depth は GetCurrentDepth から取得した 深度。GetRulesForDepth に渡すときに使う。
    const int depth = GetCurrentDepth();

    if (m_webTerrainTrial)
    {
        // grades は gradesを保持し、to_string に渡すときに使う。
        static constexpr int grades[] = { 4, 4, 3, 2, 1 };
        static constexpr int sellValues[] = { 5, 15, 30, 60, 90 };
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const int index = depth - 1;
        // type は typeを保持し、CreateRelic に渡すときに使う。
        const RelicType type = depth <= 2 ? RelicType::CashLow : RelicType::CashHigh;
        // item は CreateRelic から取得した アイテム。処理結果として呼び出し元に返す。
        auto item = CreateRelic(type, std::to_string(grades[index]) + u8"級旧器・" + sourceName);
        item.value = sellValues[index];
        return item;
    }

    const std::array<int, 5>& weights = GetRulesForDepth(depth).dropWeights;
    // roll は RandomInt から取得した roll。後続処理を続けられるか判定するために使う。
    const int roll = RandomInt(1, 100);
    // cumulative は cumulativeを保持し、条件を満たすか判定するために使う。
    int cumulative = weights[0];

    if (roll <= weights[0] + weights[1])
    {
        const bool high = roll > weights[0];
        const auto& entry = NarakuRelics::Select(NarakuRelics::GameCatalog(), high,
            static_cast<std::size_t>(depth - 1), [](int lo, int hi) { return RandomInt(lo, hi); });
        auto item = CreateRelic(high ? RelicType::CashHigh : RelicType::CashLow, NarakuRelics::SavedName(entry));
        item.weight = static_cast<float>(entry.weight);
        item.value = entry.value;
        return item;
    }

    cumulative += weights[1];
    cumulative += weights[2];

    if (roll <= cumulative)
    {
        return CreateRelic(static_cast<RelicType>(RandomInt(
            static_cast<int>(RelicType::ArmamentUpgrade), static_cast<int>(RelicType::ArmorUpgrade))), sourceName);
    }

    cumulative += weights[3];

    if (roll <= cumulative)
    {
        // specials は specialsを保持し、処理結果として呼び出し元へ返す。
        const RelicType specials[] = { RelicType::Offensive, RelicType::Survival, RelicType::MentalRecovery };
        return CreateRelic(specials[RandomInt(0, 2)], sourceName);
    }

    return CreateRelic(RelicType::Unique, u8"欲望の揺籃");
}

// Relic_Activityを取得する。
int SceneNaraku::GetRelicActivity(const RelicItem& item) const
{
    if (item.stabilized || item.broken) return 0;
    // (item.type) に応じて RelicType::CashLow と RelicType::CashHigh と RelicType::ArmamentUpgrade と RelicType::WeaponUpgrade と RelicType::ArmorUpgrade などの処理を振り分ける。
    switch (item.type)
    {
    case RelicType::CashLow: return 1;
    case RelicType::CashHigh: return 3;
    case RelicType::ArmamentUpgrade:
    case RelicType::WeaponUpgrade:
    case RelicType::ArmorUpgrade:
    case RelicType::MentalRecovery: return 2;
    case RelicType::Offensive:
    case RelicType::Survival: return 4;
    case RelicType::Unique: return 8;
    default: return 0;
    }
}

// 現在 Activityを取得する。
int SceneNaraku::GetCurrentActivity() const
{
    // activity は activityを保持し、処理結果として呼び出し元へ返す。
    int activity = 0;

    // 所持品の要素数分を順に処理する。各回で activityを更新する。
    for (const RelicItem& item : m_inventory) activity += GetRelicActivity(item);
    return activity;
}

// Relic_Sellableに該当するか判定する。
bool SceneNaraku::IsRelicSellable(const RelicItem& item) const
{
    if (item.type == RelicType::Unique) return false;
    if (item.type == RelicType::Offensive && !item.broken) return false;
    return item.value > 0;
}

// UseMentalRecoveryRelic の条件を判定して結果を返す。
bool SceneNaraku::UseMentalRecoveryRelic(int inventoryIndex)
{
    if (inventoryIndex < 0 || inventoryIndex >= static_cast<int>(m_inventory.size())) return false;
    const RelicItem& item = m_inventory[inventoryIndex];

    if (item.type != RelicType::MentalRecovery || item.broken || m_player.mental >= GetMaxMental()) return false;
    m_player.mental = std::min(GetMaxMental(), m_player.mental + 10.0f * GetMentalRecoveryMultiplier());
    m_inventory.erase(m_inventory.begin() + inventoryIndex);
    AddMessage(u8"精神力回復遺物を使用しました。");
    return true;
}

// Consume_Survival_Relicの条件を満たす場合に処理する。
bool SceneNaraku::TryConsumeSurvivalRelic(bool hpLethal, bool mentalLethal)
{
    // 所持品の要素数分を順に処理する。各回で item.brokenを更新する。item.valueを更新する。
    for (RelicItem& item : m_inventory)
    {
        if (item.type != RelicType::Survival || item.broken || !item.autoTrigger) continue;
        item.broken = true;
        item.value = 5;

        if (hpLethal) m_player.hp = 1.0f;
        if (mentalLethal) m_player.mental = 1.0f;
        AddMessage(u8"生存的遺物が致命傷を防ぎ、破損しました。");
        return true;
    }

    return false;
}

// Messageを加える。Show 中心 Notificationを処理する。
void SceneNaraku::UseFood()
{
    if (m_foodCount <= 0)
    {
        AddMessage(u8"食料を持っていません。");
        ShowCenterNotification(u8"食料がない！");
        return;
    }

    if (m_foodUseTimer > 0.0f || m_cookingTarget != CookingTarget::None) return;
    if (m_player.hp >= GetMaxHp() && m_fullness >= kFullnessMaximum && m_hydration >= kHydrationMaximum)
    {
        AddMessage(u8"体力、満腹度、水分が満タンのため食料を使いませんでした。");
        return;
    }

    m_usingHeatedFood = false;
    m_foodUseTimer = 0.5f;
    AddMessage(u8"食料を食べ始めました。");
}

// Messageを加える。m_usingHeatedFoodを更新する。
void SceneNaraku::UseHeatedFood()
{
    if (m_heatedFoodCount <= 0)
    {
        AddMessage(u8"加熱食料を持っていません。");
        return;
    }

    if (m_foodUseTimer > 0.0f || m_cookingTarget != CookingTarget::None) return;
    if (m_player.hp >= GetMaxHp() && m_fullness >= kFullnessMaximum &&
        m_hydration >= kHydrationMaximum && m_player.mental >= GetMaxMental())
    {
        AddMessage(u8"回復対象が満タンのため加熱食料を使いませんでした。");
        return;
    }

    m_usingHeatedFood = true;
    m_foodUseTimer = 0.5f;
    AddMessage(u8"加熱食料を食べ始めました。");
}

// m_fullnessを更新する。ration Fullness Ward タイマーを更新する。
void SceneNaraku::UseRationOne()
{
    if (m_rationOneCount <= 0) return;
    --m_rationOneCount;
    m_fullness = kFullnessMaximum;
    m_rationFullnessWardTimer = kRationFullnessWardDuration;
    m_rationHydrationPenaltyTimer = kRationHydrationPenaltyDuration;
    AddMessage(u8"行動食1号を使用しました。5分間満腹度が減少しません。");
}

// m_fullnessを更新する。m_player.mentalを更新する。
void SceneNaraku::UseRawFish()
{
    if (m_rawFishCount <= 0 ||
        (m_fullness >= kFullnessMaximum && m_player.mental >= GetMaxMental())) return;
    --m_rawFishCount;
    m_fullness = std::min(kFullnessMaximum, m_fullness + 10.0f);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + 5.0f);
    AddMessage(u8"見たことない魚を生で食べ、満腹度10、精神力5を回復しました。");
}

// m_fullnessを更新する。m_player.mentalを更新する。
void SceneNaraku::UseCookedFish()
{
    if (m_cookedFishCount <= 0 ||
        (m_fullness >= kFullnessMaximum && m_player.mental >= GetMaxMental())) return;
    --m_cookedFishCount;
    m_fullness = std::min(kFullnessMaximum, m_fullness + 50.0f);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + 25.0f);
    AddMessage(u8"調理済みの魚を食べ、満腹度50、精神力25を回復しました。");
}

// 水場 Quality Nameを取得する。
const char* SceneNaraku::GetWaterQualityName(WaterQuality quality) const
{
    // (quality) に応じて WaterQuality::Safe と WaterQuality::Unboiled と WaterQuality::Boiled と 既定値 などの処理を振り分ける。
    switch (quality)
    {
    case WaterQuality::Safe: return u8"安全";
    case WaterQuality::Unboiled: return u8"未煮沸";
    case WaterQuality::Boiled: return u8"煮沸済";
    default: return u8"なし";
    }
}

// m_hydrationを更新する。Food_Poisoningを反映する。
void SceneNaraku::DrinkWater(float amount, WaterQuality quality, float foodPoisoningChance)
{
    if (m_hydration >= kHydrationMaximum || amount <= 0.0f) return;
    m_hydration = std::min(kHydrationMaximum, m_hydration + amount);

    if (quality == WaterQuality::Unboiled) ApplyFoodPoisoning(foodPoisoningChance);
    AddMessage(u8"水分を25回復しました。");
}

// Food_Poisoningを反映する。
void SceneNaraku::ApplyFoodPoisoning(float chance)
{
    if (chance <= 0.0f || RandomFloat(0.0f, 1.0f) >= chance) return;
    // damage は ダメージを保持し、関連する処理で状態や値を参照するために使う。
    const float damage = m_player.hp * 0.10f;
    // hpBeforeDamage は HP 変更前 ダメージを保持し、AddDamageNumber に渡すときに使う。
    const float hpBeforeDamage = m_player.hp;
    m_player.hp = std::max(0.0f, m_player.hp - damage);
    AddDamageNumber(
        m_player.pos,
        m_player.depth,
        1.45f + GetPlayerAirborneOffset(),
        hpBeforeDamage - m_player.hp,
        true);
    AddMessage(u8"食中毒が発生し、現在HPの10%を失いました。");
}

// bottle.amountを更新する。bottle.qualityを更新する。
void SceneNaraku::DrinkFromBottle(int bottleIndex)
{
    if (bottleIndex < 0 || bottleIndex >= static_cast<int>(m_waterBottles.size()) ||
        m_hydration >= kHydrationMaximum || m_cookingTarget != CookingTarget::None) return;
    WaterBottle& bottle = m_waterBottles[static_cast<std::size_t>(bottleIndex)];

    if (bottle.amount <= 0.0f) return;
    // consumed は consumedを保持し、DrinkWater に渡すときに使う。
    const float consumed = std::min(kWaterDrinkAmount, bottle.amount);
    // quality は qualityを保持し、DrinkWater に渡すときに使う。
    const WaterQuality quality = bottle.quality;
    // poisoningChance は poisoningChanceを保持し、DrinkWater に渡すときに使う。
    const float poisoningChance = bottle.foodPoisoningChance;
    bottle.amount -= consumed;

    if (bottle.amount <= 0.0f)
    {
        bottle.amount = 0.0f;
        bottle.quality = WaterQuality::None;
        bottle.foodPoisoningChance = 0.0f;
    }

    DrinkWater(consumed, quality, poisoningChance);
}

// bottle.amountを更新する。bottle.foodPoisoningChanceを更新する。
void SceneNaraku::DiscardBottleWater(int bottleIndex)
{
    if (bottleIndex < 0 || bottleIndex >= static_cast<int>(m_waterBottles.size()) ||
        m_cookingTarget != CookingTarget::None) return;
    WaterBottle& bottle = m_waterBottles[static_cast<std::size_t>(bottleIndex)];
    bottle.amount = 0.0f;
    bottle.foodPoisoningChance = 0.0f;
    bottle.quality = WaterQuality::None;
    AddMessage(u8"水筒の中身を捨てました。");
}

// ConsumeCookingKitUse の条件を判定して結果を返す。
bool SceneNaraku::ConsumeCookingKitUse()
{
    if (m_cookingKits.empty()) return false;
    CookingKit& kit = m_cookingKits.front();
    --kit.remainingUses;

    if (kit.remainingUses <= 0) m_cookingKits.erase(m_cookingKits.begin());
    return true;
}

// Cookingを開始する。
void SceneNaraku::StartCooking(CookingTarget target, int bottleIndex)
{
    if (target == CookingTarget::None || m_cookingTarget != CookingTarget::None) return;
    if (!m_player.grounded || m_player.onRope)
    {
        AddMessage(u8"歩行可能な足場でなければ料理セットを使用できません。");
        return;
    }

    if (target == CookingTarget::HeatFood && m_foodCount <= 0) return;
    if (target == CookingTarget::CookFish && m_rawFishCount <= 0) return;
    if (target == CookingTarget::CookSizedFish &&
        (m_cookingFishSize < 0 || m_cookingFishSize >= 3 || m_rawSizedFish[static_cast<size_t>(m_cookingFishSize)] <= 0)) return;
    if (target == CookingTarget::BoilBottle)
    {
        if (bottleIndex < 0 || bottleIndex >= static_cast<int>(m_waterBottles.size())) return;
        const WaterBottle& bottle = m_waterBottles[static_cast<std::size_t>(bottleIndex)];

        if (bottle.amount <= 0.0f || bottle.quality != WaterQuality::Unboiled) return;
    }

    if (!ConsumeCookingKitUse())
    {
        AddMessage(u8"料理セットを持っていません。");
        return;
    }

    m_cookingTarget = target;
    m_cookingBottleIndex = bottleIndex;
    m_cookingTimer = kCookingDuration;
    m_cookingPreviousHp = m_player.hp;
    m_mode = Mode::Explore;

    if (target == CookingTarget::BoilBottle)
        AddMessage(u8"水の煮沸を開始しました。60秒間その場を維持してください。");
    else if (target == CookingTarget::CookFish || target == CookingTarget::CookSizedFish)
        AddMessage(u8"魚の調理を開始しました。60秒間その場を維持してください。");
    else
        AddMessage(u8"食料の加熱を開始しました。60秒間その場を維持してください。");
}

// cooking 対象を更新する。cooking Bottle インデックスを更新する。
void SceneNaraku::CancelCooking(const char* reason)
{
    if (m_cookingTarget == CookingTarget::None) return;
    m_cookingTarget = CookingTarget::None;
    m_cookingBottleIndex = -1;
    m_cookingFishSize = -1;
    m_cookingTimer = 0.0f;
    AddMessage(reason);
}

// 水場 Food Poisoning Chanceを取得する。
float SceneNaraku::GetWaterFoodPoisoningChance() const
{
    // (GetCurrentDepth()) に応じて 1 と 2 と 4 と 既定値 などの処理を振り分ける。
    switch (GetCurrentDepth())
    {
    case 1: return 0.10f;
    case 2: return 0.30f;
    case 4: return 0.80f;
    default: return 0.0f;
    }
}

// Nearby 水場 フラグを取得する。
std::uint32_t SceneNaraku::GetNearbyWaterFlags() const
{
    constexpr std::uint32_t waterMask = NarakuMap::CellAttributeWaterPuddle |
        NarakuMap::CellAttributeWaterPond | NarakuMap::CellAttributeWaterLake;
    // current は 現在を保持し、処理結果として呼び出し元へ返す。
    const std::uint32_t current = GetCellAttributeFlagsAt(
        m_player.pos, m_player.depth, m_player.floorLayerId) & waterMask;
    if (current != 0u) return current;

    // offsets[]を用意する。
    const Vec2 offsets[] = {
        { kInteractRange, 0.0f }, { -kInteractRange, 0.0f },
        { 0.0f, kInteractRange }, { 0.0f, -kInteractRange }
    };

    // offsetsの要素数分を順に処理する。
    for (const Vec2& offset : offsets)
    {
        // flags は フラグを保持し、処理結果として呼び出し元へ返す。
        const std::uint32_t flags = GetCellAttributeFlagsAt(Add(m_player.pos, offset), m_player.depth) & waterMask;

        if (flags != 0u) return flags;
    }

    return NarakuMap::CellAttributeNone;
}

// Use_Restaurantの条件を満たす場合に処理する。
bool SceneNaraku::TryUseRestaurant()
{
    if (m_money < kRestaurantPrice)
    {
        ShowCenterNotification(u8"所持金が足りません。");
        return false;
    }

    if (m_fullness >= kFullnessMaximum && m_hydration >= kHydrationMaximum &&
        m_player.hp >= GetMaxHp() && m_player.mental >= GetMaxMental())
    {
        ShowCenterNotification(u8"今は食事をする必要がありません。");
        return false;
    }

    m_money -= kRestaurantPrice;
    m_fullness = kFullnessMaximum;
    m_hydration = std::min(kHydrationMaximum, m_hydration + kFoodHydrationRecovery);
    m_player.hp = std::min(GetMaxHp(), m_player.hp + GetMaxHp() * kRestaurantHpRatio);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + GetMaxMental() * kRestaurantMentalRatio);
    SaveProgress();
    ShowCenterNotification(u8"食事で満腹度、HP、精神力、水分を回復しました。");
    return true;
}

// 地上施設 Development ステージを取得する。
int SceneNaraku::GetTownDevelopmentStage() const
{
    // rank は rankを保持し、条件を満たすか判定するために使う。
    const int rank = static_cast<int>(m_adventurerRank);

    if (m_elapsedGameDays >= 42 && rank >= static_cast<int>(AdventurerRank::Black)) return 3;
    if (m_elapsedGameDays >= 28 && rank >= static_cast<int>(AdventurerRank::Purple)) return 2;
    if (m_elapsedGameDays >= 14 && rank >= static_cast<int>(AdventurerRank::Blue)) return 1;
    return 0;
}

// Meal_Nameを取得する。
const char* SceneNaraku::GetMealName(MealId id) const
{
    // (id) に応じて MealId::FillingMeal と MealId::SpicyCurry と MealId::DeepMushroom と MealId::MountainSalad と MealId::ChefChoice などの処理を振り分ける。
    switch (id)
    {
    case MealId::FillingMeal: return u8"まんぷく飯";
    case MealId::SpicyCurry: return u8"激辛カレー";
    case MealId::DeepMushroom: return u8"深層キノコの和え物";
    case MealId::MountainSalad: return u8"山菜サラダ";
    case MealId::ChefChoice: return u8"おまかせセット";
    case MealId::FreshFish: return u8"フレッシュフィッシュ";
    case MealId::BaseSalad: return u8"サラダ";
    case MealId::HeartySet: return u8"がっつり定食";
    case MealId::FieldPaste: return u8"行動食とペースト食";
    default: return u8"なし";
    }
}

// Meal 攻撃 Multiplierを取得する。
float SceneNaraku::GetMealAttackMultiplier() const
{
    // (m_activeMeal) に応じて MealId::SpicyCurry と MealId::FreshFish と MealId::ChefChoice と MealId::HeartySet と MealId::FieldPaste などの処理を振り分ける。
    switch (m_activeMeal)
    {
    case MealId::SpicyCurry: case MealId::FreshFish: return 1.10f;
    case MealId::ChefChoice: return 1.08f;
    case MealId::HeartySet: return 1.25f;
    case MealId::FieldPaste: return 1.50f;
    default: return 1.0f;
    }
}

// Meal_Defense_Multiplierを取得する。
float SceneNaraku::GetMealDefenseMultiplier() const
{
    // (m_activeMeal) に応じて MealId::DeepMushroom と MealId::FreshFish と MealId::ChefChoice と MealId::HeartySet と MealId::FieldPaste などの処理を振り分ける。
    switch (m_activeMeal)
    {
    case MealId::DeepMushroom: case MealId::FreshFish: return 1.10f;
    case MealId::ChefChoice: return 1.08f;
    case MealId::HeartySet: return 1.25f;
    case MealId::FieldPaste: return 1.50f;
    default: return 1.0f;
    }
}

// Meal 移動 Multiplierを取得する。
float SceneNaraku::GetMealMovementMultiplier() const
{
    // (m_activeMeal) に応じて MealId::MountainSalad と MealId::BaseSalad と MealId::HeartySet と MealId::FieldPaste と 既定値 などの処理を振り分ける。
    switch (m_activeMeal)
    {
    case MealId::MountainSalad: return 1.20f;
    case MealId::BaseSalad: return 1.30f;
    case MealId::HeartySet: return 1.25f;
    case MealId::FieldPaste: return 1.50f;
    default: return 1.0f;
    }
}

// Meal 採掘 Multiplierを取得する。
float SceneNaraku::GetMealMiningMultiplier() const
{
    return m_activeMeal == MealId::MountainSalad ? 1.20f : 1.0f;
}

// Meal_Stamina_Cost_Multiplierを取得する。
float SceneNaraku::GetMealStaminaCostMultiplier() const
{
    return m_activeMeal == MealId::FieldPaste ? 0.50f : 1.0f;
}

// Armor_Nameを取得する。
const char* SceneNaraku::GetArmorName(ArmorTier tier) const
{
    // (tier) に応じて ArmorTier::Leather と ArmorTier::Iron と ArmorTier::RelicCovered と ArmorTier::RelicHardened と ArmorTier::RelicEnhanced などの処理を振り分ける。
    switch (tier)
    {
    case ArmorTier::Leather: return u8"革装備";
    case ArmorTier::Iron: return u8"鉄装備";
    case ArmorTier::RelicCovered: return u8"遺物で覆われたシリーズ";
    case ArmorTier::RelicHardened: return u8"遺物で固めたシリーズ";
    case ArmorTier::RelicEnhanced: return u8"遺物で強化されたシリーズ";
    case ArmorTier::Relic: return u8"遺物装備";
    case ArmorTier::Unknown: return u8"未知の装備";
    case ArmorTier::None: return u8"装備なし";
    default: return u8"不明な装備";
    }
}

// Armor 演出 Textを取得する。
const char* SceneNaraku::GetArmorEffectText(ArmorTier tier, bool headSlot) const
{
    // (tier) に応じて ArmorTier::Leather と ArmorTier::Iron と ArmorTier::RelicCovered と ArmorTier::RelicHardened と ArmorTier::RelicEnhanced などの処理を振り分ける。
    switch (tier)
    {
    case ArmorTier::Leather: return headSlot ? u8"防御力+4%" : u8"防御力+6%";
    case ArmorTier::Iron: return headSlot ? u8"防御力+10%" : u8"防御力+15%";
    case ArmorTier::RelicCovered: return headSlot ? u8"攻撃力+4% / 防御力+16%" : u8"攻撃力+6% / 防御力+24%";
    case ArmorTier::RelicHardened: return headSlot ? u8"防御力+32%" : u8"防御力+48%";
    case ArmorTier::RelicEnhanced: return headSlot ? u8"攻撃力+10% / 防御力+24%" : u8"攻撃力+15% / 防御力+36%";
    case ArmorTier::Relic: return headSlot ? u8"攻撃力+10% / 防御力+30%" : u8"攻撃力+15% / 防御力+45%";
    case ArmorTier::Unknown: return u8"頭・胴セットで専用効果発動";
    default: return u8"効果なし";
    }
}

// Relic Armor Set 演出が存在するか判定する。
bool SceneNaraku::HasRelicArmorSetEffect() const
{
    return m_equippedHeadArmor == ArmorTier::Relic &&
        m_equippedBodyArmor == ArmorTier::Relic;
}

// Unknown Armor Set 演出が存在するか判定する。
bool SceneNaraku::HasUnknownArmorSetEffect() const
{
    return m_equippedHeadArmor == ArmorTier::Unknown &&
        m_equippedBodyArmor == ArmorTier::Unknown;
}

// Weapon_Nameを取得する。
const char* SceneNaraku::GetWeaponName(WeaponTier tier) const
{
    // (tier) に応じて WeaponTier::RustyPickaxe と WeaponTier::NormalPickaxe と WeaponTier::SturdyPickaxe と WeaponTier::SharpPickaxe と WeaponTier::RelicPickaxe などの処理を振り分ける。
    switch (tier)
    {
    case WeaponTier::RustyPickaxe: return u8"錆びれたつるはし";
    case WeaponTier::NormalPickaxe: return u8"普通のつるはし";
    case WeaponTier::SturdyPickaxe: return u8"丈夫なつるはし";
    case WeaponTier::SharpPickaxe: return u8"鋭利なつるはし";
    case WeaponTier::RelicPickaxe: return u8"遺物付きのつるはし";
    case WeaponTier::Unknown: return u8"未知の武器";
    case WeaponTier::None: return u8"武器なし";
    default: return u8"不明な武器";
    }
}

// Weapon 演出 Textを取得する。
const char* SceneNaraku::GetWeaponEffectText(WeaponTier tier) const
{
    // (tier) に応じて WeaponTier::RustyPickaxe と WeaponTier::NormalPickaxe と WeaponTier::SturdyPickaxe と WeaponTier::SharpPickaxe と WeaponTier::RelicPickaxe などの処理を振り分ける。
    switch (tier)
    {
    case WeaponTier::RustyPickaxe: return u8"攻撃力+0% / 採掘速度+0%";
    case WeaponTier::NormalPickaxe: return u8"攻撃力+0% / 採掘速度+35%";
    case WeaponTier::SturdyPickaxe: return u8"攻撃力+0% / 採掘速度+80%";
    case WeaponTier::SharpPickaxe: return u8"攻撃力+0% / 採掘速度+100%";
    case WeaponTier::RelicPickaxe: return u8"攻撃力+0% / 採掘速度+150%";
    case WeaponTier::Unknown: return u8"1秒溜め / 前方直線即死 / CT5秒";
    default: return u8"効果なし";
    }
}

// Buy_Armorの条件を満たす場合に処理する。
bool SceneNaraku::TryBuyArmor(ArmorTier tier, bool headSlot, bool useMaterials)
{
    // materialPrices は マテリアル Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int materialPrices[][2] = { { 10, 15 }, { 150, 200 }, { 200, 300 }, { 250, 350 }, { 350, 400 }, { 5000, 6000 } };
    // moneyPrices は 所持金 Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int moneyPrices[][2] = { { 10, 15 }, { 150, 200 }, { 1000, 1500 }, { 1250, 1750 }, { 1750, 2000 }, { 25000, 30000 } };
    // armamentCosts は armamentCostsを保持し、RemoveStoredRelics に渡すときに使う。
    static const int armamentCosts[][2] = { { 0, 0 }, { 0, 0 }, { 3, 4 }, { 4, 6 }, { 7, 10 }, { 17, 19 } };
    // armorCosts は armorCostsを保持し、RemoveStoredRelics に渡すときに使う。
    static const int armorCosts[][2] = { { 0, 0 }, { 0, 0 }, { 5, 7 }, { 7, 9 }, { 5, 7 }, { 15, 19 } };
    // tierIndex は tier インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t tierIndex = static_cast<std::size_t>(tier);
    // slotIndex は 枠 インデックスを保持し、配列や一覧の参照位置を指定する。
    const int slotIndex = headSlot ? 0 : 1;
    std::array<bool, static_cast<std::size_t>(ArmorTier::Count)>& owned = headSlot ? m_ownedHeadArmor : m_ownedBodyArmor;

    if (owned[tierIndex]) return false;

    // priceを用意する。
    // price は priceを保持し、条件を満たすか判定するために使う。
    const int price = useMaterials ? materialPrices[tierIndex][slotIndex] : moneyPrices[tierIndex][slotIndex];
    // armamentIndex は armament インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t armamentIndex = static_cast<std::size_t>(RelicType::ArmamentUpgrade);
    // armorIndex は armor インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t armorIndex = static_cast<std::size_t>(RelicType::ArmorUpgrade);

    if (m_money < price || (useMaterials && (CountStoredRelics(RelicType::ArmamentUpgrade) < armamentCosts[tierIndex][slotIndex] ||
        CountStoredRelics(RelicType::ArmorUpgrade) < armorCosts[tierIndex][slotIndex])))
    {
        AddMessage(u8"購入に必要な金額または遺物が不足しています。");
        return false;
    }

    // m_moneyを更新する。
    m_money -= price;

    if (useMaterials)
    {
        RemoveStoredRelics(RelicType::ArmamentUpgrade, armamentCosts[tierIndex][slotIndex]);
        RemoveStoredRelics(RelicType::ArmorUpgrade, armorCosts[tierIndex][slotIndex]);
        m_loadoutRelics[armamentIndex] = std::min(m_loadoutRelics[armamentIndex], CountStoredRelics(RelicType::ArmamentUpgrade));
        m_loadoutRelics[armorIndex] = std::min(m_loadoutRelics[armorIndex], CountStoredRelics(RelicType::ArmorUpgrade));
    }

    owned[tierIndex] = true;
    AddMessage(u8"装備を購入しました。");
    SaveProgress();
    return true;
}

// Buy_Weaponの条件を満たす場合に処理する。
bool SceneNaraku::TryBuyWeapon(WeaponTier tier, bool useMaterials)
{
    // materialPrices は マテリアル Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int materialPrices[] = { 5, 500, 1250, 1500, 5000 };
    // moneyPrices は 所持金 Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int moneyPrices[] = { 5, 500, 1250, 1500, 25000 };
    // armamentCosts は armamentCostsを保持し、RemoveStoredRelics に渡すときに使う。
    static const int armamentCosts[] = { 0, 0, 0, 0, 11 };
    // weaponCosts は weaponCostsを保持し、RemoveStoredRelics に渡すときに使う。
    static const int weaponCosts[] = { 0, 0, 0, 0, 21 };
    // tierIndex は tier インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t tierIndex = static_cast<std::size_t>(tier);

    if (m_ownedWeapons[tierIndex]) return false;

    // priceを用意する。
    // price は priceを保持し、条件を満たすか判定するために使う。
    const int price = useMaterials ? materialPrices[tierIndex] : moneyPrices[tierIndex];
    // armamentIndex は armament インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t armamentIndex = static_cast<std::size_t>(RelicType::ArmamentUpgrade);
    // weaponIndex は weapon インデックスを保持し、配列や一覧の参照位置を指定する。
    const std::size_t weaponIndex = static_cast<std::size_t>(RelicType::WeaponUpgrade);

    if (m_money < price || (useMaterials && (CountStoredRelics(RelicType::ArmamentUpgrade) < armamentCosts[tierIndex] ||
        CountStoredRelics(RelicType::WeaponUpgrade) < weaponCosts[tierIndex])))
    {
        AddMessage(u8"購入に必要な金額または遺物が不足しています。");
        return false;
    }

    // m_moneyを更新する。
    m_money -= price;

    if (useMaterials)
    {
        RemoveStoredRelics(RelicType::ArmamentUpgrade, armamentCosts[tierIndex]);
        RemoveStoredRelics(RelicType::WeaponUpgrade, weaponCosts[tierIndex]);
        m_loadoutRelics[armamentIndex] = std::min(m_loadoutRelics[armamentIndex], CountStoredRelics(RelicType::ArmamentUpgrade));
        m_loadoutRelics[weaponIndex] = std::min(m_loadoutRelics[weaponIndex], CountStoredRelics(RelicType::WeaponUpgrade));
    }

    m_ownedWeapons[tierIndex] = true;
    AddMessage(u8"武器を購入しました。");
    SaveProgress();
    return true;
}

// 現在 Weightを取得する。
float SceneNaraku::GetCurrentWeight() const
{
    // 初期装備のつるはし重量10から計算を始めます。
    float weight = 10.0f;

    // 所持している旧器の重量をすべて足します。
    for (const RelicItem& item : m_inventory) weight += item.weight;

    // 食料は1個につき重量1として扱います。
    weight += static_cast<float>(m_foodCount);
    weight += static_cast<float>(m_heatedFoodCount);
    weight += static_cast<float>(m_rationOneCount) * kRationOneWeight;
    weight += static_cast<float>(m_rawFishCount + m_cookedFishCount) * kUnknownFishWeight;

    // m_rawSizedFishの要素数分を順に処理する。各回で weightを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t i = 0; i < m_rawSizedFish.size(); ++i)
        weight += static_cast<float>(m_rawSizedFish[i] + m_cookedSizedFish[i]) * kSizedFishWeights[i];
    weight += static_cast<float>(m_cartridgeCount) * kCartridgeWeight;
    weight += static_cast<float>(m_waterBottles.size()) * kWaterBottleWeight;
    weight += static_cast<float>(m_cookingKits.size()) * kCookingKitWeight;
    weight += static_cast<float>(m_portableLights.size()) * kPortableLightWeight;

    // 合計重量を返します。
    return weight;
}

// Pickup_Weight_Limitを取得する。
float SceneNaraku::GetPickupWeightLimit() const
{
    return std::max(kPickupWeightLimit, GetMaxWeight());
}

// Weight_Rateを取得する。
float SceneNaraku::GetWeightRate() const
{
    return GetCurrentWeight() / GetMaxWeight();
}

// Move 速度を取得する。
float SceneNaraku::GetMoveSpeed() const
{
    // levelMove は level 移動を保持し、関連する処理で状態や値を参照するために使う。
    const float levelMove = 1.0f + (2.50f - 1.0f) * GetLevelGrowth();
    // speed は 速度を保持し、処理結果として呼び出し元へ返す。
    float speed = m_debugPlayerParams.walkSpeed * levelMove * (1.0f + GetEquipmentBonus().walkSpeed);

    // 重量70%以上では移動速度を25%下げます。
    if (GetWeightRate() >= 0.70f) speed *= 0.75f;

    // 重量補正済みの歩行速度を返します。
    return RoundToHundredth(speed * GetMealMovementMultiplier());
}

// Stamina_Costを取得する。
float SceneNaraku::GetStaminaCost(float baseCost, bool applyStandardReduction) const
{
    const float reduction = applyStandardReduction ? kStandardStaminaConsumptionScale : 1.0f;
    // cost は costを保持し、処理結果として呼び出し元へ返す。
    float cost = baseCost * reduction * GetDepthLevelStaminaConsumptionMultiplier() * GetMealStaminaCostMultiplier();

    if ((GetCellAttributeFlagsAt(m_player.pos, m_player.depth, m_player.floorLayerId) &
        NarakuMap::CellAttributeWaterPuddle) != 0u)
        cost *= 1.20f;
    if (GetWeightRate() >= 0.90f) cost *= 2.0f;
    if (m_fullness <= 10.0f) cost *= 1.50f;
    else if (m_fullness <= 30.0f) cost *= 1.25f;
    return cost;
}

// 深度 Level Stamina Consumption Multiplierを取得する。
float SceneNaraku::GetDepthLevelStaminaConsumptionMultiplier() const
{
    if (m_webTerrainTrial)
    {
        static constexpr float baseline[] = { 1.0f, 1.2f, 1.5f, 1.9f, 2.4f };
        const float depthMultiplier = baseline[GetCurrentDepth() - 1];
        return 1.0f + (depthMultiplier - 1.0f) * (1.0f - GetWebTerrainProtection());
    }

    return GetDepthLevelMultiplier(kStaminaConsumptionMultipliers, GetCurrentDepth(), m_level);
}

// 深度 Level Stamina Recovery Multiplierを取得する。
float SceneNaraku::GetDepthLevelStaminaRecoveryMultiplier() const
{
    if (m_webTerrainTrial)
    {
        static constexpr float baseline[] = { 1.0f, 0.9f, 0.8f, 0.7f, 0.6f };
        const float depthMultiplier = baseline[GetCurrentDepth() - 1];
        return 1.0f + (depthMultiplier - 1.0f) * (1.0f - GetWebTerrainProtection());
    }

    return GetDepthLevelMultiplier(kStaminaRecoveryMultipliers, GetCurrentDepth(), m_level);
}

// 深度 Level Mental Consumption Multiplierを取得する。
float SceneNaraku::GetDepthLevelMentalConsumptionMultiplier() const
{
    return GetDepthLevelMultiplier(kMentalConsumptionMultipliers, GetCurrentDepth(), m_level);
}

// 深度 Level Fullness Consumption Multiplierを取得する。
float SceneNaraku::GetDepthLevelFullnessConsumptionMultiplier() const
{
    if (m_webTerrainTrial)
    {
        static constexpr float baseline[] = { 1.0f, 1.1f, 1.2f, 1.35f, 1.5f };
        const float depthMultiplier = baseline[GetCurrentDepth() - 1];
        return 1.0f + (depthMultiplier - 1.0f) * (1.0f - GetWebTerrainProtection());
    }

    return GetDepthLevelMultiplier(kFullnessConsumptionMultipliers, GetCurrentDepth(), m_level);
}

// Spend_Staminaが可能か判定する。
bool SceneNaraku::CanSpendStamina(float baseCost, bool applyStandardReduction) const
{
    // 深度・レベル、重量、飢餓の補正後の消費量を支払えるか返します。
    return m_player.stamina >= GetStaminaCost(baseCost, applyStandardReduction) && m_player.stamina > 0.0f;
}

// m_player.staminaを更新する。
void SceneNaraku::SpendStamina(float baseCost, bool applyStandardReduction)
{
    // 各補正後の消費量を差し引き、0未満にならないようにします。
    m_player.stamina = std::max(
        0.0f, m_player.stamina - GetStaminaCost(baseCost, applyStandardReduction));
}

// 現在 深度を取得する。
int SceneNaraku::GetCurrentDepth() const
{
    if (m_webTerrainTrial)
    {
        // y は Y座標を保持し、処理結果として呼び出し元へ返す。
        const float y = m_player.feetWorldY;

        if (y > m_webTerrainBoundaryY + 0.5f) return 1;
        if (y >= -26.4735f) return 2;
        if (y >= -204.0f) return 3;
        return y >= -370.0f ? 4 : 5;
    }

    if (m_mode == Mode::Loading && m_loadingSourceGateIndex >= 0 &&
        m_loadingSourceGateIndex < static_cast<int>(m_layerGates.size()))
    {
        // destination は 移動先を保持し、配列や一覧の参照位置を指定する。
        const int destination = m_layerGates[m_loadingSourceGateIndex].destinationAreaIndex;

        if (destination >= 0 && destination < static_cast<int>(m_areas.size()))
            return ClampDepth(m_areas[destination].depth);
    }

    if (m_currentAreaIndex >= 0 && m_currentAreaIndex < static_cast<int>(m_areas.size()))
    {
        return ClampDepth(m_areas[m_currentAreaIndex].depth);
    }

    return 1;
}

// 深度 Exp Multiplierを取得する。
float SceneNaraku::GetDepthExpMultiplier(int depth) const { return GetRulesForDepth(depth).regularExp; }
// 深度 移動 Exp Multiplierを取得する。
float SceneNaraku::GetDepthMovementExpMultiplier(int depth) const { return GetRulesForDepth(depth).movementExp; }
// 深度 報酬 Multiplierを取得する。
float SceneNaraku::GetDepthRewardMultiplier(int depth) const { return GetRulesForDepth(depth).reward; }
// 深度 Stay 報酬 Multiplierを取得する。
float SceneNaraku::GetDepthStayRewardMultiplier(int depth) const { return GetRulesForDepth(depth).stayReward; }

// 頭は4割、胴は6割の配分で防具の軽減率を合算する。
float SceneNaraku::GetWebTerrainProtection() const
{
    static constexpr float protection[] = { 0.10f, 0.20f, 0.32f, 0.50f, 0.42f, 0.55f, 0.65f, 0.0f };
    static_assert(std::size(protection) == static_cast<std::size_t>(ArmorTier::Count));
    return protection[static_cast<int>(m_equippedHeadArmor)] * 0.4f +
        protection[static_cast<int>(m_equippedBodyArmor)] * 0.6f;
}

// Level_Growthを取得する。
float SceneNaraku::GetLevelGrowth() const
{
    if (m_webTerrainTrial) return 0.0f;
    // t は tを保持し、exp に渡すときに使う。
    const float t = static_cast<float>(std::max(0, std::min(99, m_level - 1))) / 99.0f;
    return (1.0f - std::exp(-0.5f * t)) / (1.0f - std::exp(-0.5f));
}

// Equipment_Bonusを取得する。
SceneNaraku::EquipmentBonus SceneNaraku::GetEquipmentBonus() const
{
    // bonus は bonusを保持し、処理結果として呼び出し元へ返す。
    EquipmentBonus bonus;
    auto addArmor = [&bonus](ArmorTier tier, bool head)
    {
        // slot は 枠を保持し、関連する処理で状態や値を参照するために使う。
        const float slot = head ? 0.4f : 0.6f;

        // (tier) に応じて ArmorTier::Leather と ArmorTier::Iron と ArmorTier::RelicCovered と ArmorTier::RelicHardened と ArmorTier::RelicEnhanced などの処理を振り分ける。
        switch (tier)
        {
        case ArmorTier::Leather: bonus.defense += 0.10f * slot; break;
        case ArmorTier::Iron: bonus.defense += 0.25f * slot; break;
        case ArmorTier::RelicCovered: bonus.attack += 0.10f * slot; bonus.defense += 0.40f * slot; break;
        case ArmorTier::RelicHardened: bonus.defense += 0.80f * slot; break;
        case ArmorTier::RelicEnhanced: bonus.attack += 0.25f * slot; bonus.defense += 0.60f * slot; break;
        case ArmorTier::Relic:
            bonus.attack += head ? 0.10f : 0.15f;
            bonus.defense += head ? 0.30f : 0.45f;
            break;
        case ArmorTier::Unknown:
            break;
        default: break;
        }
    };
    addArmor(m_equippedHeadArmor, true);
    addArmor(m_equippedBodyArmor, false);

    if (HasRelicArmorSetEffect())
    {
        bonus.maxWeight += 1.00f;
        bonus.walkSpeed += 0.20f;
        bonus.runSpeed += 1.00f;
        bonus.hpRecoveryPerSecond += 2.0f;
        bonus.attack += 0.25f;
        bonus.miningSpeed += 0.50f;
    }

    if (HasUnknownArmorSetEffect())
    {
        bonus.maxWeight += 3.00f;
        bonus.walkSpeed += 0.75f;
        bonus.runSpeed += 4.50f;
        bonus.hpRecoveryMaxRatioPerSecond += 0.02f;
        bonus.attack += 1.00f;
        bonus.defense += 3.45f;
        bonus.miningSpeed += 1.00f;
    }

    // (m_equippedWeapon) に応じて WeaponTier::NormalPickaxe と WeaponTier::SturdyPickaxe と WeaponTier::SharpPickaxe と WeaponTier::RelicPickaxe と 既定値 などの処理を振り分ける。
    switch (m_equippedWeapon)
    {
    case WeaponTier::NormalPickaxe: bonus.miningSpeed += 0.35f; break;
    case WeaponTier::SturdyPickaxe: bonus.miningSpeed += 0.80f; break;
    case WeaponTier::SharpPickaxe: bonus.miningSpeed += 1.00f; break;
    case WeaponTier::RelicPickaxe: bonus.miningSpeed += 1.50f; break;
    default: break;
    }

    if (m_webTerrainTrial)
    {
        // 試作では武器ごとに攻撃力を変え、防具で耐久と消耗対策を調整する。
        static constexpr float weaponAttack[] = { 0.0f, 0.25f, 0.65f, 1.10f, 1.80f, 0.0f, 0.0f };
        static_assert(std::size(weaponAttack) == static_cast<std::size_t>(WeaponTier::Count));
        bonus.attack += weaponAttack[static_cast<int>(m_equippedWeapon)];
        const float protection = GetWebTerrainProtection();
        bonus.maxHp += protection * 2.0f;
        bonus.maxStamina += protection;
        bonus.maxMental += protection;
    }

    return bonus;
}

// 最大 HPを取得する。
float SceneNaraku::GetMaxHp() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kPlayerBaseMaxHp + (1200.0f - kPlayerBaseMaxHp) * GetLevelGrowth();
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().maxHp));
}

// 最大 Staminaを取得する。
float SceneNaraku::GetMaxStamina() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kPlayerBaseMaxStamina + (800.0f - kPlayerBaseMaxStamina) * GetLevelGrowth();
    // hungerScale は hunger 倍率を保持し、処理結果として呼び出し元へ返す。
    const float hungerScale = m_fullness <= 10.0f ? 0.70f : (m_fullness <= 25.0f ? 0.90f : 1.0f);
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().maxStamina) * hungerScale);
}

// 最大 Mentalを取得する。
float SceneNaraku::GetMaxMental() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kPlayerBaseMaxMental + (700.0f - kPlayerBaseMaxMental) * GetLevelGrowth();
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().maxMental));
}

// 最大 Weightを取得する。
float SceneNaraku::GetMaxWeight() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kMaxWeight + (500.0f - kMaxWeight) * GetLevelGrowth();
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().maxWeight));
}

// Stamina_Recovery_Multiplierを取得する。
float SceneNaraku::GetStaminaRecoveryMultiplier() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = 1.0f + (5.40f - 1.0f) * GetLevelGrowth();
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().staminaRecovery));
}

// Mental_Recovery_Multiplierを取得する。
float SceneNaraku::GetMentalRecoveryMultiplier() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = 1.0f + (2.50f - 1.0f) * GetLevelGrowth();
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().mentalRecovery));
}

// 攻撃 Powerを取得する。
float SceneNaraku::GetAttackPower() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kPlayerBaseAttack * (1.0f + (3.0f - 1.0f) * GetLevelGrowth());
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().attack) * GetMealAttackMultiplier());
}

// Defense_Multiplierを取得する。
float SceneNaraku::GetDefenseMultiplier() const
{
    // levelValue は level 値を保持し、処理結果として呼び出し元へ返す。
    const float levelValue = kPlayerBaseDefense * (1.0f + (4.50f - 1.0f) * GetLevelGrowth());
    return RoundToHundredth(levelValue * (1.0f + GetEquipmentBonus().defense) * GetMealDefenseMultiplier());
}

// Run 速度を取得する。
float SceneNaraku::GetRunSpeed() const
{
    // levelMove は level 移動を保持し、処理結果として呼び出し元へ返す。
    const float levelMove = 1.0f + (2.50f - 1.0f) * GetLevelGrowth();
    return RoundToHundredth(m_debugPlayerParams.runSpeed * levelMove * (1.0f + GetEquipmentBonus().runSpeed) *
        GetMealMovementMultiplier());
}

// ロープ 速度を取得する。
float SceneNaraku::GetRopeSpeed(bool ascending) const
{
    // maximum は 最大を保持し、関連する処理で状態や値を参照するために使う。
    const float maximum = ascending ? 2.50f : 12.0f;
    // levelSpeed は level 速度を保持し、処理結果として呼び出し元へ返す。
    const float levelSpeed = 1.0f + (maximum - 1.0f) * GetLevelGrowth();
    // bonus は GetEquipmentBonus から取得した bonus。後続の計算や参照に使う。
    const EquipmentBonus bonus = GetEquipmentBonus();
    return RoundToHundredth(m_debugPlayerParams.ropeSpeed * levelSpeed *
        (1.0f + (ascending ? bonus.ropeAscentSpeed : bonus.ropeDescentSpeed)) * GetMealMovementMultiplier());
}

// 採掘 速度 Multiplierを取得する。
float SceneNaraku::GetMiningSpeedMultiplier() const
{
    // levelSpeed は level 速度を保持し、処理結果として呼び出し元へ返す。
    const float levelSpeed = 1.0f + (10.0f - 1.0f) * GetLevelGrowth();
    return RoundToHundredth(levelSpeed * (1.0f + GetEquipmentBonus().miningSpeed) * GetMealMiningMultiplier());
}

// m_player.hpを更新する。m_player.staminaを更新する。
void SceneNaraku::PreserveResourceRatios(float oldMaxHp, float oldMaxStamina, float oldMaxMental)
{
    // hpRatio は HP 比率を保持し、関連する処理で状態や値を参照するために使う。
    const float hpRatio = oldMaxHp > 0.0f ? m_player.hp / oldMaxHp : 1.0f;
    // staminaRatio は スタミナ 比率を保持し、関連する処理で状態や値を参照するために使う。
    const float staminaRatio = oldMaxStamina > 0.0f ? m_player.stamina / oldMaxStamina : 1.0f;
    // mentalRatio は 精神力 比率を保持し、関連する処理で状態や値を参照するために使う。
    const float mentalRatio = oldMaxMental > 0.0f ? m_player.mental / oldMaxMental : 1.0f;
    m_player.hp = std::max(0.0f, std::min(GetMaxHp(), GetMaxHp() * hpRatio));
    m_player.stamina = std::max(0.0f, std::min(GetMaxStamina(), GetMaxStamina() * staminaRatio));
    m_player.mental = std::max(0.0f, std::min(GetMaxMental(), GetMaxMental() * mentalRatio));
}

// Required_Expを取得する。
int SceneNaraku::GetRequiredExp(int level) const
{
    // anchorLevels は anchorLevelsを保持し、条件を満たすか判定するために使う。
    static const int anchorLevels[] = { 1, 10, 20, 30, 40, 50, 60, 70, 80, 90, 99 };
    // anchorExp は anchorExpを保持し、処理結果として呼び出し元へ返す。
    static const int anchorExp[] = { 100, 1000, 4000, 7500, 12000, 25000, 87500, 156000, 468000, 785625, 1500000 };
    level = std::max(1, std::min(99, level));

    // iが10未満の範囲を順に処理する。
    for (int i = 0; i < 10; ++i)
    {
        if (level > anchorLevels[i + 1]) continue;
        const float span = static_cast<float>(anchorLevels[i + 1] - anchorLevels[i]);
        // t は tを保持し、pow に渡すときに使う。
        const float t = span > 0.0f ? static_cast<float>(level - anchorLevels[i]) / span : 0.0f;
        // ratio は 比率を保持し、pow に渡すときに使う。
        const double ratio = static_cast<double>(anchorExp[i + 1]) / static_cast<double>(anchorExp[i]);
        return static_cast<int>(std::llround(static_cast<double>(anchorExp[i]) * std::pow(ratio, t)));
    }

    return anchorExp[10];
}

// m_level100OverflowExpを更新する。現在 Expを更新する。
void SceneNaraku::AwardExp(int amount)
{
    if (m_webTerrainTrial) return;
    if (amount <= 0) return;
    if (m_level >= 100)
    {
        m_level100OverflowExp += amount;

        // 条件 (m_level100OverflowExp >= kLevel100ProtectionExp && m_levelProtection < std::numer など を満たす間繰り返す。各回で m_level100OverflowExpを更新する。
        while (m_level100OverflowExp >= kLevel100ProtectionExp && m_levelProtection < std::numeric_limits<int>::max())
        {
            m_level100OverflowExp -= kLevel100ProtectionExp;
            ++m_levelProtection;
        }

        return;
    }

    // 現在 Expを更新する。
    m_currentExp += amount;

    // 条件 (m_level < 100) を満たす間繰り返す。各回で 現在 Expを更新する。PreserveResourceRatiosを処理する。
    while (m_level < 100)
    {
        // required は GetRequiredExp から取得した required。後続処理を続けられるか判定するために使う。
        const int required = GetRequiredExp(m_level);

        if (m_currentExp < required) break;
        // oldHp は GetMaxHp から取得した old HP。PreserveResourceRatios に渡すときに使う。
        const float oldHp = GetMaxHp();
        // oldStamina は GetMaxStamina から取得した old スタミナ。PreserveResourceRatios に渡すときに使う。
        const float oldStamina = GetMaxStamina();
        // oldMental は GetMaxMental から取得した old 精神力。PreserveResourceRatios に渡すときに使う。
        const float oldMental = GetMaxMental();
        m_currentExp -= required;
        ++m_level;
        PreserveResourceRatios(oldHp, oldStamina, oldMental);
        ShowCenterNotification(u8"レベルが上がった！");
    }

    if (m_level >= 100 && m_currentExp > 0)
    {
        m_level100OverflowExp += m_currentExp;
        m_currentExp = 0;

        // 条件 (m_level100OverflowExp >= kLevel100ProtectionExp && m_levelProtection < std::numer など を満たす間繰り返す。各回で m_level100OverflowExpを更新する。
        while (m_level100OverflowExp >= kLevel100ProtectionExp && m_levelProtection < std::numeric_limits<int>::max())
        {
            m_level100OverflowExp -= kLevel100ProtectionExp;
            ++m_levelProtection;
        }
    }
}

// Expを表示用に整形する。
std::string SceneNaraku::FormatExp(std::int64_t value) const
{
    if (value < 1000) return std::to_string(value);
    // stream は streamを保持し、処理結果として呼び出し元へ返す。
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(1) << static_cast<double>(value) / 1000.0 << 'k';
    return stream.str();
}

// Death_Level_Lossを取得する。
int SceneNaraku::GetDeathLevelLoss(DeathCause cause) const
{
    // (cause) に応じて DeathCause::Fall と DeathCause::UpperLoad と DeathCause::Enemy と DeathCause::Starvation と 既定値 などの処理を振り分ける。
    switch (cause)
    {
    case DeathCause::Fall: return 5;
    case DeathCause::UpperLoad: return 3;
    case DeathCause::Enemy:
    case DeathCause::Starvation: return 2;
    default: return 1;
    }
}

// Death_Penaltyを反映する。
void SceneNaraku::ApplyDeathPenalty(DeathCause cause)
{
    if (m_webTerrainTrial) return;
    // oldHp は GetMaxHp から取得した old HP。PreserveResourceRatios に渡すときに使う。
    const float oldHp = GetMaxHp();
    // oldStamina は GetMaxStamina から取得した old スタミナ。PreserveResourceRatios に渡すときに使う。
    const float oldStamina = GetMaxStamina();
    // oldMental は GetMaxMental から取得した old 精神力。PreserveResourceRatios に渡すときに使う。
    const float oldMental = GetMaxMental();
    // loss は lossを作業値として保持し、処理中に更新する。
    int loss = std::min(GetDeathLevelLoss(cause), std::max(0, m_level - 1));
    m_result.levelBeforeDeath = m_level;
    const int protectedLevels = std::min(loss, m_levelProtection);
    m_levelProtection -= protectedLevels;
    m_result.protectionConsumed = protectedLevels;
    loss -= protectedLevels;
    m_level = std::max(1, m_level - loss);
    m_result.levelAfterDeath = m_level;
    m_currentExp = 0;
    m_level100OverflowExp = 0;
    PreserveResourceRatios(oldHp, oldStamina, oldMental);
}

// Abandon_Penaltyを反映する。
void SceneNaraku::ApplyAbandonPenalty()
{
    if (m_webTerrainTrial) return;
    if (m_level <= 1 && m_currentExp <= 0) return;
    // progress は 進捗を保持し、関連する処理で状態や値を参照するために使う。
    const float progress = static_cast<float>(m_level) +
        static_cast<float>(m_currentExp) / static_cast<float>(GetRequiredExp(m_level));
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    const float result = std::max(1.0f, progress - 0.5f);
    m_level = std::max(1, std::min(100, static_cast<int>(std::floor(result))));

    if (m_level >= 100) m_currentExp = 0;
    else m_currentExp = static_cast<int>(std::round((result - std::floor(result)) * GetRequiredExp(m_level)));
}

// プレイヤー Damageを反映する。
void SceneNaraku::ApplyPlayerDamage(float damage, DeathCause cause, const char* reason)
{
    // applied は appliedを保持し、条件を満たすか判定するために使う。
    const float applied = std::max(1.0f, damage / std::max(1.0f, GetDefenseMultiplier()));

    if (cause != DeathCause::Fall && cause != DeathCause::Starvation &&
        m_player.hp - applied <= 0.0f && TryConsumeSurvivalRelic(true, false)) return;
    // hpBeforeDamage は HP 変更前 ダメージを保持し、関連する処理で状態や値を参照するために使う。
    const float hpBeforeDamage = m_player.hp;
    m_player.hp = std::max(0.0f, m_player.hp - applied);
    // hpLost は HP Lostを保持し、条件を満たすか判定するために使う。
    const float hpLost = hpBeforeDamage - m_player.hp;

    if (hpLost > 0.0f)
    {
        // airborneOffset は airborne オフセットを保持し、AddDamageNumber に渡すときに使う。
        const float airborneOffset = m_player.onRope
            ? m_player.feetWorldY - GetGroundWorldY(
                m_player.pos, m_player.depth, m_player.floorLayerId)
            : GetPlayerAirborneOffset();
        AddDamageNumber(m_player.pos, m_player.depth, 1.45f + airborneOffset, hpLost, true);
    }

    if (m_player.hp <= 0.0f) StartDeath(reason, cause);
}

// Mental_Damageを反映する。
void SceneNaraku::ApplyMentalDamage(float damage, DeathCause cause, const char* reason)
{
    if (m_player.mental - damage <= 0.0f && TryConsumeSurvivalRelic(false, true)) return;
    m_player.mental = std::max(0.0f, m_player.mental - damage);

    if (m_player.mental <= 0.0f) StartDeath(reason, cause);
}

// 件数 Stored Relicsを処理する。
int SceneNaraku::CountStoredRelics(RelicType type) const
{
    return static_cast<int>(std::count_if(m_storedInventory.begin(), m_storedInventory.end(),
        [type](const RelicItem& item) { return item.type == type; }));
}

// Stored_Relicsを取り除く。
bool SceneNaraku::RemoveStoredRelics(RelicType type, int count)
{
    if (count < 0 || CountStoredRelics(type) < count) return false;
    // 継続条件 it != m_storedInventory.end() && count > 0 を満たす間繰り返す。各回で itを更新する。
    // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (auto it = m_storedInventory.begin(); it != m_storedInventory.end() && count > 0;)
    {
        if (it->type == type) { it = m_storedInventory.erase(it); --count; }
        else ++it;
    }

    return count == 0;
}

// Nearに該当するか判定する。
bool SceneNaraku::IsNear(const Vec2& a, const Vec2& b, float range) const
{
    // 2点間距離が指定範囲内かを返します。
    return Distance(a, b) <= range;
}

// Normalizeを処理する。
SceneNaraku::Vec2 SceneNaraku::Normalize(const Vec2& value) const
{
    // ベクトルの長さを計算します。
    float length = std::sqrt(value.x * value.x + value.y * value.y);

    // 長さがほぼ0ならゼロ除算を避けてゼロベクトルを返します。
    if (length <= 0.0001f) return { 0.0f, 0.0f };

    // 各成分を長さで割って正規化します。
    return { value.x / length, value.y / length };
}

// 距離を処理する。
float SceneNaraku::Distance(const Vec2& a, const Vec2& b) const
{
    // X成分の差を計算します。
    float dx = a.x - b.x;

    // Y成分の差を計算します。
    float dy = a.y - b.y;

    // ピタゴラスの定理で距離を返します。
    return std::sqrt(dx * dx + dy * dy);
}

// Dotを処理する。
float SceneNaraku::Dot(const Vec2& a, const Vec2& b) const
{
    // 2Dベクトルの内積を返します。
    return a.x * b.x + a.y * b.y;
}

// Addを処理する。
SceneNaraku::Vec2 SceneNaraku::Add(const Vec2& a, const Vec2& b) const
{
    // 2Dベクトル同士を加算します。
    return { a.x + b.x, a.y + b.y };
}

// 点同士の差を取り移動方向や距離の計算に使うベクトルを返す。
SceneNaraku::Vec2 SceneNaraku::Sub(const Vec2& a, const Vec2& b) const
{
    // 2Dベクトル同士を減算します。
    return { a.x - b.x, a.y - b.y };
}

// Mulを処理する。
SceneNaraku::Vec2 SceneNaraku::Mul(const Vec2& a, float scalar) const
{
    // 2Dベクトルにスカラーを掛けます。
    return { a.x * scalar, a.y * scalar };
}

// Inside 床に該当するか判定する。
bool SceneNaraku::IsInsideFloor(const FloorRegion& floor, const Vec2& pos) const
{
    // 床矩形の左端から右端までに入っているかを調べます。
    const bool insideX = pos.x >= floor.center.x - floor.halfSize.x && pos.x <= floor.center.x + floor.halfSize.x;

    // 床矩形の奥端から手前端までに入っているかを調べます。
    const bool insideY = pos.y >= floor.center.y - floor.halfSize.y && pos.y <= floor.center.y + floor.halfSize.y;

    // XとYの両方が範囲内なら床上として扱います。
    return insideX && insideY;
}

// 床 Atを検索する。
const SceneNaraku::FloorRegion* SceneNaraku::FindFloorAt(
    const Vec2& pos,
    float depth,
    int preferredLayerId) const
{
    // kFloorDepthTolerance は k 床 深度 Toleranceの固定値。分岐する境界の判定に使う。
    constexpr float kFloorDepthTolerance = 0.20f;

    // find 床を用意する。
    // findFloor は find 床を保持し、処理結果として呼び出し元へ返す。
    const auto findFloor = [this, &pos, depth](int requiredLayerId) -> const FloorRegion*
    {
        // 床 Regionsの要素数分を順に処理する。
        for (const FloorRegion& floor : m_floorRegions)
        {
            if ((requiredLayerId >= 0 && floor.layerId != requiredLayerId) ||
                std::fabs(floor.depth - depth) > kFloorDepthTolerance ||
                !IsInsideFloor(floor, pos))
            {
                continue;
            }

            // レイヤー インデックスを用意する。
            // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, floor.layerId);

            if (layerIndex >= 0)
            {
                const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
                // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
                int cellX = -1;
                // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
                int cellZ = -1;
                // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
                float fracX = 0.0f;
                // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
                float fracZ = 0.0f;

                if (!TryGetLayerCellAt(layer, pos, cellX, cellZ, fracX, fracZ) ||
                    !NarakuMap::IsCellWalkable(layer, cellX, cellZ))
                {
                    continue;
                }
            }

            // &floorを返す。
            return &floor;
        }

        return nullptr;
    };

    // 条件 (preferredLayerId >= 0) を確認する。
    if (preferredLayerId >= 0)
    {
        // preferredIndex は preferred インデックスを保持し、一覧から対象を特定するために使う。
        const int preferredIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, preferredLayerId);

        if (preferredIndex >= 0 && preferredIndex < static_cast<int>(m_runtimeMap.terrainLayers.size()))
        {
            return findFloor(preferredLayerId);
        }
    }

    return findFloor(-1);
}

// 床 Atが存在するか判定する。
bool SceneNaraku::HasFloorAt(const Vec2& pos, float depth, int preferredLayerId) const
{
    // 床ポインタが見つかるかどうかだけを真偽値に変換します。
    return FindFloorAt(pos, depth, preferredLayerId) != nullptr;
}

// Stand_Atが可能か判定する。
bool SceneNaraku::CanStandAt(const Vec2& pos, float depth, int preferredLayerId) const
{
    if (!HasFloorAt(pos, depth, preferredLayerId))
    {
        return false;
    }

    // フラグを用意する。
    // flags は GetCellAttributeFlagsAt から取得した フラグ。処理結果として呼び出し元に返す。
    const std::uint32_t flags = GetCellAttributeFlagsAt(pos, depth, preferredLayerId);
    return (flags & (NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeRemoved |
        NarakuMap::CellAttributeHole)) == 0u;
}

// セル Attribute フラグ Atを取得する。
std::uint32_t SceneNaraku::GetCellAttributeFlagsAt(
    const Vec2& pos,
    float depth,
    int preferredLayerId) const
{
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexAt(pos, depth, 0.20f, preferredLayerId);

    if (layerIndex < 0 || layerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
    {
        return NarakuMap::CellAttributeNone;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;
    // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
    float fracX = 0.0f;
    // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
    float fracZ = 0.0f;

    if (!TryGetLayerCellAt(layer, pos, cellX, cellZ, fracX, fracZ))
    {
        return NarakuMap::CellAttributeNone;
    }

    // フラグを用意する。
    // flags は GetCellAttributeFlags から取得した フラグ。処理結果として呼び出し元に返す。
    std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);

    if (!NarakuMap::IsCellWalkable(layer, cellX, cellZ))
    {
        flags |= NarakuMap::CellAttributeBlocked;
    }

    return flags;
}

// m_fullnessを更新する。m_player.mentalを更新する。
void SceneNaraku::UseSizedFish(FishSize fishSize, bool cooked)
{
    // index は インデックスを保持し、配列や一覧の参照位置を指定する。
    const size_t index = static_cast<size_t>(fishSize);

    if (index >= m_rawSizedFish.size()) return;
    std::array<int, 3>& counts = cooked ? m_cookedSizedFish : m_rawSizedFish;

    if (counts[index] <= 0 || (m_fullness >= kFullnessMaximum && m_player.mental >= GetMaxMental())) return;
    --counts[index];
    const float fullness = cooked ? kCookedSizedFishFullness[index] : kRawSizedFishFullness[index];
    // mental は 精神力を保持し、条件を満たすか判定するために使う。
    const float mental = cooked ? kCookedSizedFishMental[index] : kRawSizedFishMental[index];
    m_fullness = std::min(kFullnessMaximum, m_fullness + fullness);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + mental);
    AddMessage(u8"魚を食べました。");
}

// Fishing 地点 Rechargeの状態を進める。
void SceneNaraku::UpdateFishingPointRecharge(double gameSeconds)
{
    const auto update = [gameSeconds](std::vector<FishingPoint>& points)
    {
        // pointsの要素数分を順に処理する。各回で point.remainingUsesを更新する。point.rechargeGameSecondsを更新する。
        for (FishingPoint& point : points)
        {
            if (point.remainingUses >= kFishingMaximumUses)
            {
                point.remainingUses = kFishingMaximumUses;
                point.rechargeGameSeconds = 0.0;
                continue;
            }

            point.rechargeGameSeconds += std::max(0.0, gameSeconds);

            // 条件 (point.rechargeGameSeconds >= kFishingRechargeGameSeconds && point.remainingUses < など を満たす間繰り返す。各回で point.rechargeGameSecondsを更新する。
            while (point.rechargeGameSeconds >= kFishingRechargeGameSeconds && point.remainingUses < kFishingMaximumUses)
            {
                point.rechargeGameSeconds -= kFishingRechargeGameSeconds;
                ++point.remainingUses;
            }

            if (point.remainingUses >= kFishingMaximumUses) point.rechargeGameSeconds = 0.0;
        }
    };
    update(m_fishingPoints);

    // indexがstatic_cast<int>(m_areas.size())未満の範囲を順に処理する。各回で updateを処理する。
    for (int index = 0; index < static_cast<int>(m_areas.size()); ++index)
        if (index != m_currentAreaIndex) update(m_areas[static_cast<size_t>(index)].fishingPoints);
}

// Fishing_Confirmを描画する。
void SceneNaraku::DrawFishingConfirm()
{
    // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({ viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f }, ImGuiCond_Always, { 0.5f, 0.5f });
    ImGui::SetNextWindowSize({ 390.0f, 155.0f }, ImGuiCond_Always);
    NarakuUi::Begin(u8"釣り地点", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

    if (m_fishingPointIndex >= 0 && m_fishingPointIndex < static_cast<int>(m_fishingPoints.size()))
    {
        const FishingPoint& point = m_fishingPoints[static_cast<size_t>(m_fishingPointIndex)];
        ImGui::Text(u8"水場: %s / 残り回数: %d / %d", point.lake ? u8"湖" : u8"池",
            point.remainingUses, kFishingMaximumUses);
        ImGui::TextDisabled(u8"開始時に最大スタミナの10%%を消費します。");

        if (ImGui::Button(u8"釣る", { 120.0f, 0.0f })) StartFishing(m_fishingPointIndex);
        ImGui::SameLine();
    }

    if (NarakuUi::BackButton(u8"戻る", { 120.0f, 0.0f }))
    {
        m_fishingPointIndex = -1;
        m_mode = Mode::Explore;
    }

    ImGui::End();
}

// Fishingを開始する。
void SceneNaraku::StartFishing(int pointIndex)
{
    if (pointIndex < 0 || pointIndex >= static_cast<int>(m_fishingPoints.size())) return;
    FishingPoint& point = m_fishingPoints[static_cast<size_t>(pointIndex)];

    if (GetCurrentDepth() != 5) { AddMessage(u8"釣りは第五層の池・湖で行えます。"); return; }
    // staminaCost は スタミナ Costを保持し、条件を満たすか判定するために使う。
    const float staminaCost = GetMaxStamina() * kFishingStartStaminaRatio;

    if (point.remainingUses <= 0) { AddMessage(u8"この釣り地点では現在釣れません。"); return; }
    if (m_player.stamina < staminaCost) { AddMessage(u8"釣りを始めるスタミナが足りません。"); return; }
    if (GetCurrentWeight() + kSizedFishWeights.back() > GetPickupWeightLimit())
    { AddMessage(u8"大きな魚を持てる重量の空きがありません。"); return; }
    m_player.stamina -= staminaCost;
    --point.remainingUses;

    if (point.remainingUses == kFishingMaximumUses - 1) point.rechargeGameSeconds = 0.0;
    SaveCurrentAreaState();
    m_fishingPointIndex = pointIndex;
    m_fishingPhase = FishingPhase::Waiting;
    m_fishingTimer = RandomFloat(5.0f, 15.0f);
    m_fishingPreviousHp = m_player.hp;
    m_mode = Mode::Explore;
    AddMessage(u8"釣りを開始しました。反応があったらFキーを押してください。");
}

// m_fishingPhaseを更新する。fishing 地点 インデックスを更新する。
void SceneNaraku::CancelFishing(const char* reason)
{
    if (m_fishingPhase == FishingPhase::None) return;
    m_fishingPhase = FishingPhase::None;
    m_fishingPointIndex = -1;
    m_fishingTimer = 0.0f;

    if (reason && *reason) AddMessage(reason);
}

// CancelFishingを処理する。Messageを加える。
void SceneNaraku::CompleteFishing()
{
    if (m_fishingPointIndex < 0 || m_fishingPointIndex >= static_cast<int>(m_fishingPoints.size()))
    { CancelFishing(nullptr); return; }
    FishingPoint& point = m_fishingPoints[static_cast<size_t>(m_fishingPointIndex)];
    // roll は RandomFloat から取得した roll。後続処理を続けられるか判定するために使う。
    const float roll = RandomFloat(0.0f, 1.0f);

    if (point.lake && GetCurrentDepth() == 5 && roll < 0.05f)
    {
        ++m_rawFishCount;
        AddMessage(u8"見たことない魚を釣り上げました。");
    }
    else
    {
        // sizeRoll は RandomFloat から取得した サイズ Roll。後続の計算や参照に使う。
        const float sizeRoll = RandomFloat(0.0f, 1.0f);
        // size は サイズを保持し、配列や一覧の参照位置を指定する。
        int size = 0;

        if (point.lake) size = sizeRoll < 0.30f ? 0 : (sizeRoll < 0.70f ? 1 : 2);
        else size = sizeRoll < 0.60f ? 0 : (sizeRoll < 0.85f ? 1 : 2);
        ++m_rawSizedFish[static_cast<size_t>(size)];
        // names は namesを保持し、string に渡すときに使う。
        static const char* names[] = { u8"魚（小）", u8"魚（中）", u8"魚（大）" };
        AddMessage((std::string(names[size]) + u8"を釣り上げました。").c_str());
    }

    m_fishingPhase = FishingPhase::None;
    m_fishingPointIndex = -1;
    SaveCurrentAreaState();
}

// Fishingの状態を進める。
void SceneNaraku::UpdateFishing(float dt)
{
    if (m_fishingPhase == FishingPhase::None) return;
    if (IsActionUIBackTrigger()) { CancelFishing(u8"釣りを中断しました。"); return; }
    if (m_lastFrameMovementDistance > 0.001f || m_player.attackTimer > 0.0f ||
        m_player.stepTimer > 0.0f || m_player.hp < m_fishingPreviousHp || !m_player.grounded || m_player.onRope)
    { CancelFishing(u8"行動または被弾により釣りが中断されました。"); return; }
    m_fishingPreviousHp = m_player.hp;
    m_fishingTimer -= dt;

    if (m_fishingPhase == FishingPhase::Waiting)
    {
        if (IsActionInteractTrigger()) { CancelFishing(u8"早く引きすぎて魚を逃しました。"); return; }
        if (m_fishingTimer <= 0.0f)
        {
            m_fishingPhase = FishingPhase::Bite;
            m_fishingTimer = m_fishingPoints[static_cast<size_t>(m_fishingPointIndex)].lake ? 1.25f : 1.0f;
            AddMessage(u8"反応あり！ Fキーで引き上げます。");
        }
    }
    else if (m_fishingPhase == FishingPhase::Bite)
    {
        if (IsActionInteractTrigger()) { m_fishingPhase = FishingPhase::Landing; m_fishingTimer = kFishingLandingDuration; }
        else if (m_fishingTimer <= 0.0f) CancelFishing(u8"魚を逃しました。");
    }
    else if (m_fishingPhase == FishingPhase::Landing && m_fishingTimer <= 0.0f) CompleteFishing();
}

// IntersectsEnvironmentCollider の条件を判定して結果を返す。
bool SceneNaraku::IntersectsEnvironmentCollider(
    const Vec2& position,
    float feetWorldY,
    float characterRadius,
    float characterHeight) const
{
    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。各回で swapを処理する。placement.xを更新する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        // resourceIt は find_if から取得した resourceIt。後続処理を続けられるか判定するために使う。
        const auto resourceIt = std::find_if(m_environmentModels.begin(), m_environmentModels.end(),
            [&](const EnvironmentModelResource& resource) { return resource.id == object.modelId; });
        if (resourceIt == m_environmentModels.end() || !resourceIt->colliderEnabled) continue;
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, object.layerId);

        if (layerIndex < 0) continue;
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[static_cast<size_t>(layerIndex)];
        // footprintX は footprint X座標を保持し、swap に渡すときに使う。
        int footprintX = resourceIt->footprintX;
        // footprintZ は footprint Z座標を保持し、swap に渡すときに使う。
        int footprintZ = resourceIt->footprintZ;

        if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);
        // placement は placementを保持し、GetGroundWorldY に渡すときに使う。
        Vec2 placement = { object.xz.x, object.xz.z };

        if (object.footprintAnchored)
        {
            placement.x += static_cast<float>(footprintX - 1) * layer.cellSize * 0.5f;
            placement.y += static_cast<float>(footprintZ - 1) * layer.cellSize * 0.5f;
        }

        // ratioX は 比率 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioX = object.scaleX / std::max(0.001f, resourceIt->defaultScale.x);
        // ratioY は 比率 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioY = object.scaleY / std::max(0.001f, resourceIt->defaultScale.y);
        // ratioZ は 比率 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioZ = object.scaleZ / std::max(0.001f, resourceIt->defaultScale.z);
        // groundY は ground Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float groundY = (object.followTerrain
            ? GetGroundWorldY(placement, layer.layerDepth) : object.worldY) + object.offsetY;
        // center は 中心を保持し、条件を満たすか判定するために使う。
        const DirectX::XMFLOAT3 center = {
            placement.x + resourceIt->colliderCenter.x * ratioX,
            groundY + resourceIt->colliderCenter.y * ratioY,
            placement.y + resourceIt->colliderCenter.z * ratioZ };
        // half は halfを保持し、条件を満たすか判定するために使う。
        const DirectX::XMFLOAT3 half = {
            resourceIt->colliderSize.x * ratioX * 0.5f,
            resourceIt->colliderSize.y * ratioY * 0.5f,
            resourceIt->colliderSize.z * ratioZ * 0.5f };
        if (feetWorldY >= center.y + half.y || feetWorldY + characterHeight <= center.y - half.y) continue;
        // closestX は closest X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestX = std::max(center.x - half.x, std::min(position.x, center.x + half.x));
        // closestZ は closest Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestZ = std::max(center.z - half.z, std::min(position.y, center.z + half.z));
        // dx は dxを保持し、条件を満たすか判定するために使う。
        const float dx = position.x - closestX;
        // dz は dzを保持し、条件を満たすか判定するために使う。
        const float dz = position.y - closestZ;

        if (dx * dx + dz * dz < characterRadius * characterRadius) return true;
    }

    return false;
}

// Environment Vertical 衝突判定を解決する。
void SceneNaraku::ResolveEnvironmentVerticalCollision(
    Vec2& position,
    float previousFeetWorldY,
    float& feetWorldY,
    float& verticalSpeed,
    float characterRadius,
    float characterHeight) const
{
    constexpr float separation = 0.01f;

    // m_runtimeMap.environmentObjectsの要素数分を順に処理する。各回で swapを処理する。placement.xを更新する。
    for (const NarakuMap::EnvironmentObject& object : m_runtimeMap.environmentObjects)
    {
        // resourceIt は find_if から取得した resourceIt。後続処理を続けられるか判定するために使う。
        const auto resourceIt = std::find_if(m_environmentModels.begin(), m_environmentModels.end(),
            [&](const EnvironmentModelResource& resource) { return resource.id == object.modelId; });
        if (resourceIt == m_environmentModels.end() || !resourceIt->colliderEnabled) continue;
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, object.layerId);

        if (layerIndex < 0) continue;
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[static_cast<size_t>(layerIndex)];
        // footprintX は footprint X座標を保持し、swap に渡すときに使う。
        int footprintX = resourceIt->footprintX;
        // footprintZ は footprint Z座標を保持し、swap に渡すときに使う。
        int footprintZ = resourceIt->footprintZ;

        if ((object.rotationQuarterTurns & 1) != 0) std::swap(footprintX, footprintZ);
        // placement は placementを保持し、GetGroundWorldY に渡すときに使う。
        Vec2 placement = { object.xz.x, object.xz.z };

        if (object.footprintAnchored)
        {
            placement.x += static_cast<float>(footprintX - 1) * layer.cellSize * 0.5f;
            placement.y += static_cast<float>(footprintZ - 1) * layer.cellSize * 0.5f;
        }

        // ratioX は 比率 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioX = object.scaleX / std::max(0.001f, resourceIt->defaultScale.x);
        // ratioY は 比率 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioY = object.scaleY / std::max(0.001f, resourceIt->defaultScale.y);
        // ratioZ は 比率 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float ratioZ = object.scaleZ / std::max(0.001f, resourceIt->defaultScale.z);
        // groundY は ground Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float groundY = (object.followTerrain
            ? GetGroundWorldY(placement, layer.layerDepth) : object.worldY) + object.offsetY;
        // centerX は 中心 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float centerX = placement.x + resourceIt->colliderCenter.x * ratioX;
        // centerY は 中心 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float centerY = groundY + resourceIt->colliderCenter.y * ratioY;
        // centerZ は 中心 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float centerZ = placement.y + resourceIt->colliderCenter.z * ratioZ;
        // halfX は half X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float halfX = resourceIt->colliderSize.x * ratioX * 0.5f;
        // halfY は half Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float halfY = resourceIt->colliderSize.y * ratioY * 0.5f;
        // halfZ は half Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float halfZ = resourceIt->colliderSize.z * ratioZ * 0.5f;
        // minX は 最小 X座標を保持し、fabs に渡すときに使う。
        const float minX = centerX - halfX;
        // maxX は 最大 X座標を保持し、fabs に渡すときに使う。
        const float maxX = centerX + halfX;
        // minY は 最小 Y座標を保持し、条件を満たすか判定するために使う。
        const float minY = centerY - halfY;
        // maxY は 最大 Y座標を保持し、条件を満たすか判定するために使う。
        const float maxY = centerY + halfY;
        // minZ は 最小 Z座標を保持し、fabs に渡すときに使う。
        const float minZ = centerZ - halfZ;
        // maxZ は 最大 Z座標を保持し、fabs に渡すときに使う。
        const float maxZ = centerZ + halfZ;
        // closestX は closest X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestX = std::max(minX, std::min(position.x, maxX));
        // closestZ は closest Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestZ = std::max(minZ, std::min(position.y, maxZ));
        // dx は dxを保持し、条件を満たすか判定するために使う。
        const float dx = position.x - closestX;
        // dz は dzを保持し、条件を満たすか判定するために使う。
        const float dz = position.y - closestZ;

        if (dx * dx + dz * dz >= characterRadius * characterRadius) continue;

        // 条件 (verticalSpeed > 0.0f && previousFeetWorldY + characterHeight <= minY && feetWorld など を確認する。
        if (verticalSpeed > 0.0f && previousFeetWorldY + characterHeight <= minY && feetWorldY + characterHeight > minY)
        {
            feetWorldY = minY - characterHeight - separation;
            verticalSpeed = 0.0f;
            continue;
        }

        if (verticalSpeed <= 0.0f && previousFeetWorldY >= maxY && feetWorldY < maxY)
        {
            // left は fabs から取得した left。後続処理を続けられるか判定するために使う。
            const float left = std::fabs(position.x - minX);
            // right は fabs から取得した right。後続処理を続けられるか判定するために使う。
            const float right = std::fabs(maxX - position.x);
            // north は fabs から取得した north。後続処理を続けられるか判定するために使う。
            const float north = std::fabs(position.y - minZ);
            // south は fabs から取得した south。後続の計算や参照に使う。
            const float south = std::fabs(maxZ - position.y);
            // nearest は nearestを保持し、条件を満たすか判定するために使う。
            const float nearest = std::min(std::min(left, right), std::min(north, south));

            if (nearest == left) position.x = minX - characterRadius - separation;
            else if (nearest == right) position.x = maxX + characterRadius + separation;
            else if (nearest == north) position.y = minZ - characterRadius - separation;
            else position.y = maxZ + characterRadius + separation;
        }
    }
}

// Traverse_Groundが可能か判定する。
bool SceneNaraku::CanTraverseGround(
    const Vec2& from,
    const Vec2& to,
    float depth,
    float characterRadius,
    float characterHeight,
    int preferredLayerId) const
{
    if (!HasFloorAt(to, depth, preferredLayerId))
    {
        return false;
    }

    // from 高さを用意する。
    // fromHeight は SampleTerrainHeightOffsetAt から取得した from 高さ。後続の計算や参照に使う。
    const float fromHeight = SampleTerrainHeightOffsetAt(from, depth, preferredLayerId);
    // toHeight は SampleTerrainHeightOffsetAt から取得した to 高さ。後続の計算や参照に使う。
    const float toHeight = SampleTerrainHeightOffsetAt(to, depth, preferredLayerId);
    // climbDelta は climb 差分を保持し、条件を満たすか判定するために使う。
    const float climbDelta = toHeight - fromHeight;
    // dropDelta は drop 差分を保持し、条件を満たすか判定するために使う。
    const float dropDelta = fromHeight - toHeight;
    // fromFlags は GetCellAttributeFlagsAt から取得した from フラグ。後続の計算や参照に使う。
    const std::uint32_t fromFlags = GetCellAttributeFlagsAt(from, depth, preferredLayerId);
    // toFlags は GetCellAttributeFlagsAt から取得した to フラグ。後続処理を続けられるか判定するために使う。
    const std::uint32_t toFlags = GetCellAttributeFlagsAt(to, depth, preferredLayerId);

    if ((toFlags & NarakuMap::CellAttributeHole) != 0u)
    {
        return false;
    }

    // dropAllowed は dropAllowedのフラグ。条件分岐の切り替えに使う。
    const bool dropAllowed = ((fromFlags | toFlags) & NarakuMap::CellAttributeDropAllowed) != 0u;
    // cliffEdge は cliffEdgeのフラグ。条件分岐の切り替えに使う。
    const bool cliffEdge = ((fromFlags | toFlags) & NarakuMap::CellAttributeCliffEdge) != 0u;

    // 条件 (climbDelta > kMaxWalkClimbHeight + kSlopeHeightTolerance) を確認する。
    if (climbDelta > kMaxWalkClimbHeight + kSlopeHeightTolerance)
    {
        return false;
    }

    // 条件 (dropDelta > kMaxWalkDropHeight + kSlopeHeightTolerance && !dropAllowed) を確認する。
    if (dropDelta > kMaxWalkDropHeight + kSlopeHeightTolerance && !dropAllowed)
    {
        return false;
    }

    // 条件 (cliffEdge && dropDelta > kCliffEdgeBlockDropHeight + kSlopeHeightTolerance && !dr など を確認する。
    if (cliffEdge && dropDelta > kCliffEdgeBlockDropHeight + kSlopeHeightTolerance && !dropAllowed)
    {
        return false;
    }

    // 条件 (IntersectsEnvironmentCollider( to, GetGroundWorldY(to, depth, preferredLayerId),  など を確認する。
    if (IntersectsEnvironmentCollider(
        to,
        GetGroundWorldY(to, depth, preferredLayerId),
        characterRadius,
        characterHeight))
    {
        return false;
    }

    // trueを返す。
    return true;
}

// Traverse_Airが可能か判定する。
bool SceneNaraku::CanTraverseAir(
    const Vec2& to,
    float depth,
    float characterRadius,
    float characterHeight,
    int preferredLayerId) const
{
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    int layerIndex = FindLayerIndexAt(to, depth, 0.20f, preferredLayerId);

    if (layerIndex < 0 && preferredLayerId >= 0)
    {
        layerIndex = FindLayerIndexAt(to, depth);
    }

    if (layerIndex < 0 || m_runtimeMap.terrainLayers[layerIndex].previewOnly)
    {
        layerIndex = -1;
        // highestFloor は lowest から取得した highest 床。後続処理を続けられるか判定するために使う。
        float highestFloor = std::numeric_limits<float>::lowest();

        // indexがstatic_cast<int>(m_runtimeMap.terrainLayers.size())未満の範囲を順に処理する。各回で レイヤー インデックスを更新する。highest 床を更新する。
        // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int index = 0; index < static_cast<int>(m_runtimeMap.terrainLayers.size()); ++index)
        {
            const auto& candidate = m_runtimeMap.terrainLayers[index];

            if (candidate.previewOnly || !HasFloorAt(to, candidate.layerDepth, candidate.id)) continue;
            // height は GetGroundWorldY から取得した 高さ。後続処理を続けられるか判定するために使う。
            const float height = GetGroundWorldY(to, candidate.layerDepth, candidate.id);

            if (height <= m_player.feetWorldY + kSlopeHeightTolerance && height > highestFloor)
            {
                layerIndex = index;
                highestFloor = height;
            }
        }
    }

    if (layerIndex < 0 || layerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
    {
        return false;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;
    // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
    float fracX = 0.0f;
    // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
    float fracZ = 0.0f;

    if (!TryGetLayerCellAt(layer, to, cellX, cellZ, fracX, fracZ))
    {
        return false;
    }

    // フラグを用意する。
    // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
    const std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);

    if ((flags & NarakuMap::CellAttributeRemoved) != 0u)
    {
        return false;
    }

    // 条件 ((flags & NarakuMap::CellAttributeBlocked) == 0u && GetGroundWorldY(to, layer.laye など を確認する。
    if ((flags & NarakuMap::CellAttributeBlocked) == 0u &&
        GetGroundWorldY(to, layer.layerDepth, layer.id) > m_player.feetWorldY + kSlopeHeightTolerance)
    {
        return false;
    }

    // 条件 (IntersectsEnvironmentCollider(to, m_player.feetWorldY, characterRadius, character など を確認する。
    if (IntersectsEnvironmentCollider(to, m_player.feetWorldY, characterRadius, characterHeight))
    {
        return false;
    }

    // trueを返す。
    return true;
}

// 床 Moveを解決する。
SceneNaraku::Vec2 SceneNaraku::ResolveFloorMove(
    const Vec2& from,
    const Vec2& to,
    float depth,
    float characterRadius,
    float characterHeight,
    float* resolvedDepth,
    int preferredLayerId,
    int* resolvedLayerId) const
{
    // currentDepth は 現在 深度を保持し、条件を満たすか判定するために使う。
    float currentDepth = depth;
    // currentLayerId は 現在 レイヤー IDを保持し、条件を満たすか判定するために使う。
    int currentLayerId = preferredLayerId;
    // tryTraverseConnection は tryTraverseConnectionを保持し、条件を満たすか判定するために使う。
    auto tryTraverseConnection =
        [this, characterRadius, characterHeight](
            const Vec2& stepFrom,
            const Vec2& stepTo,
            float sourceDepth,
            int sourceLayerId,
            float& outTargetDepth,
            int& outTargetLayerId) -> bool
    {
        if (stepFrom.x == stepTo.x && stepFrom.y == stepTo.y) return false;
        // sourceLayerIndex は 元 レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int sourceLayerIndex = FindLayerIndexAt(stepFrom, sourceDepth, 0.20f, sourceLayerId);

        if (sourceLayerIndex < 0 || sourceLayerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
        {
            return false;
        }

        // & sourceLayerを用意する。
        const NarakuMap::TerrainLayer& sourceLayer =
            m_runtimeMap.terrainLayers[static_cast<std::size_t>(sourceLayerIndex)];
        // fromCellX は from セル X座標を保持し、条件を満たすか判定するために使う。 fromCellZ は from セル Z座標を保持し、条件を満たすか判定するために使う。 toCellX は to セル X座標を保持し、条件を満たすか判定するために使う。 toCellZ は to セル Z座標を保持し、条件を満たすか判定するために使う。
        int fromCellX = -1, fromCellZ = -1, toCellX = -1, toCellZ = -1;
        // fractionX は fraction X座標を保持し、条件を満たすか判定するために使う。 fractionZ は fraction Z座標を保持し、条件を満たすか判定するために使う。
        float fractionX = 0.0f, fractionZ = 0.0f;

        if (TryGetLayerCellAt(sourceLayer, stepFrom, fromCellX, fromCellZ, fractionX, fractionZ) &&
            TryGetLayerCellAt(sourceLayer, stepTo, toCellX, toCellZ, fractionX, fractionZ) &&
            fromCellX == toCellX && fromCellZ == toCellZ)
        {
            return false;
        }

        if (!m_runtimeMap.pieceNames.empty() && sourceLayer.baseWorldY == 0.0f)
        {
            // 生成済みの週次マップにも適用するため、隣接する基底床の継ぎ目を実行時に判定する。
            const FloorRegion* targetFloor = FindFloorAt(stepTo, sourceDepth);
            // targetIndex は 対象 インデックスを保持し、配列や一覧の参照位置を指定する。
            const int targetIndex = targetFloor != nullptr
                ? NarakuMap::FindLayerIndexById(m_runtimeMap, targetFloor->layerId) : -1;
            if (targetIndex >= 0 && targetIndex != sourceLayerIndex)
            {
                const auto& targetLayer = m_runtimeMap.terrainLayers[static_cast<std::size_t>(targetIndex)];
                // halfX は half X座標を保持し、fabs に渡すときに使う。
                const float halfX = (sourceLayer.gridWidth - 1) * sourceLayer.cellSize * 0.5f;
                // halfZ は half Z座標を保持し、fabs に渡すときに使う。
                const float halfZ = (sourceLayer.gridHeight - 1) * sourceLayer.cellSize * 0.5f;
                // centerDX は 中心 DXを保持し、fabs に渡すときに使う。
                const float centerDX = targetLayer.center.x - sourceLayer.center.x;
                // centerDZ は 中心 DZを保持し、fabs に渡すときに使う。
                const float centerDZ = targetLayer.center.z - sourceLayer.center.z;
                // sameGrid は sameGridのフラグ。対象の状態を表すために使う。
                const bool sameGrid = targetLayer.baseWorldY == 0.0f &&
                    targetLayer.gridWidth == sourceLayer.gridWidth && targetLayer.gridHeight == sourceLayer.gridHeight &&
                    targetLayer.cellSize == sourceLayer.cellSize;
                // acrossX は across X座標のフラグ。条件分岐の切り替えに使う。
                const bool acrossX = sameGrid && centerDZ == 0.0f &&
                    std::fabs(std::fabs(centerDX) - 2.0f * halfX) < 0.001f && stepTo.x != stepFrom.x;
                // acrossZ は across Z座標のフラグ。条件分岐の切り替えに使う。
                const bool acrossZ = sameGrid && centerDX == 0.0f &&
                    std::fabs(std::fabs(centerDZ) - 2.0f * halfZ) < 0.001f && stepTo.y != stepFrom.y;
                if (acrossX || acrossZ)
                {
                    const float edge = acrossX ? sourceLayer.center.x + std::copysign(halfX, centerDX)
                        : sourceLayer.center.z + std::copysign(halfZ, centerDZ);
                    // t は tを保持し、条件を満たすか判定するために使う。
                    const float t = acrossX ? (edge - stepFrom.x) / (stepTo.x - stepFrom.x)
                        : (edge - stepFrom.y) / (stepTo.y - stepFrom.y);
                    if (t >= 0.0f && t <= 1.0f)
                    {
                        // seam は seamを保持し、FindLayerIndexAt に渡すときに使う。
                        Vec2 seam = { stepFrom.x + (stepTo.x - stepFrom.x) * t,
                            stepFrom.y + (stepTo.y - stepFrom.y) * t };
                        if (acrossX) seam.x = edge;
                        else seam.y = edge;
                        // seamOnBothLayers は seamOnBothLayersのフラグ。対象の状態を表すために使う。
                        const bool seamOnBothLayers =
                            FindLayerIndexAt(seam, sourceDepth, 0.20f, sourceLayer.id) == sourceLayerIndex &&
                            FindLayerIndexAt(seam, targetLayer.layerDepth, 0.20f, targetLayer.id) == targetIndex;
                        // seamDelta は seam 差分を保持し、fabs に渡すときに使う。
                        const float seamDelta = seamOnBothLayers
                            ? GetGroundWorldY(seam, targetLayer.layerDepth, targetLayer.id) -
                                GetGroundWorldY(seam, sourceDepth, sourceLayer.id)
                            : std::numeric_limits<float>::max();
                        // flags は フラグを保持し、関連する処理で状態や値を参照するために使う。
                        const auto flags = GetCellAttributeFlagsAt(stepFrom, sourceDepth, sourceLayer.id) |
                            GetCellAttributeFlagsAt(stepTo, targetLayer.layerDepth, targetLayer.id);
                        // cliffDrop は cliffDropのフラグ。条件分岐の切り替えに使う。
                        const bool cliffDrop = (flags & NarakuMap::CellAttributeCliffEdge) != 0u &&
                            (flags & NarakuMap::CellAttributeDropAllowed) == 0u &&
                            -seamDelta > kCliffEdgeBlockDropHeight + kSlopeHeightTolerance;
                        if (std::fabs(seamDelta) <= kMaxWalkClimbHeight && !cliffDrop &&
                            CanStandAt(stepFrom, sourceDepth, sourceLayer.id) &&
                            !IntersectsEnvironmentCollider(stepTo,
                                GetGroundWorldY(stepTo, targetLayer.layerDepth, targetLayer.id),
                                characterRadius, characterHeight))
                        {
                            outTargetDepth = targetLayer.layerDepth;
                            outTargetLayerId = targetLayer.id;
                            return true;
                        }
                    }
                }
            }
        }

        // isInEndpointCell は is In Endpoint セルを保持し、条件を満たすか判定するために使う。
        const auto isInEndpointCell = [this](
            const NarakuMap::TerrainLayer& layer,
            const Vec2& position,
            const Vec2& endpoint) -> bool
        {
            // positionX は 位置 X座標を保持し、処理結果として呼び出し元へ返す。
            int positionX = -1;
            // positionZ は 位置 Z座標を保持し、処理結果として呼び出し元へ返す。
            int positionZ = -1;
            // endpointX は endpoint X座標を保持し、処理結果として呼び出し元へ返す。
            int endpointX = -1;
            // endpointZ は endpoint Z座標を保持し、処理結果として呼び出し元へ返す。
            int endpointZ = -1;
            // fractionX は fraction X座標を保持し、条件を満たすか判定するために使う。
            float fractionX = 0.0f;
            // fractionZ は fraction Z座標を保持し、条件を満たすか判定するために使う。
            float fractionZ = 0.0f;

            if (!TryGetLayerCellAt(layer, position, positionX, positionZ, fractionX, fractionZ) ||
                !TryGetLayerCellAt(layer, endpoint, endpointX, endpointZ, fractionX, fractionZ))
            {
                return false;
            }

            return positionX == endpointX && positionZ == endpointZ;
        };

        // m_runtimeMap.floorWalkConnectionsの要素数分を順に処理する。各回で 対象 レイヤー IDを更新する。元 Endpointを更新する。
        for (const NarakuMap::FloorWalkConnection& connection : m_runtimeMap.floorWalkConnections)
        {
            // targetLayerId は 対象 レイヤー IDを保持し、条件を満たすか判定するために使う。
            int targetLayerId = -1;
            // sourceEndpoint は 元 Endpointを保持し、条件を満たすか判定するために使う。
            Vec2 sourceEndpoint = {};
            // targetEndpoint は 対象 Endpointを保持し、条件を満たすか判定するために使う。
            Vec2 targetEndpoint = {};

            if (connection.fromLayerId == sourceLayer.id)
            {
                targetLayerId = connection.toLayerId;
                sourceEndpoint = { connection.fromXZ.x, connection.fromXZ.z };
                targetEndpoint = { connection.toXZ.x, connection.toXZ.z };
            }
            else if (connection.toLayerId == sourceLayer.id)
            {
                targetLayerId = connection.fromLayerId;
                sourceEndpoint = { connection.toXZ.x, connection.toXZ.z };
                targetEndpoint = { connection.fromXZ.x, connection.fromXZ.z };
            }
            else
            {
                continue;
            }

            // 対象 レイヤー インデックスを用意する。
            // targetLayerIndex は 対象 レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
            const int targetLayerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, targetLayerId);

            if (targetLayerIndex < 0 || targetLayerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
            {
                continue;
            }

            const NarakuMap::TerrainLayer& targetLayer =
                m_runtimeMap.terrainLayers[static_cast<std::size_t>(targetLayerIndex)];
            // overlappingEndpoints は overlappingEndpointsのフラグ。対象の状態を表すために使う。
            const bool overlappingEndpoints = Distance(sourceEndpoint, targetEndpoint) <= 0.001f;
            const Vec2& sourceTest = overlappingEndpoints ? stepTo : stepFrom;

            if (!isInEndpointCell(sourceLayer, sourceTest, sourceEndpoint) ||
                !isInEndpointCell(targetLayer, stepTo, targetEndpoint) ||
                isInEndpointCell(targetLayer, stepFrom, targetEndpoint))
            {
                continue;
            }

            // 対象 深度を用意する。
            // targetDepth は 対象 深度を保持し、条件を満たすか判定するために使う。
            const float targetDepth = targetLayer.layerDepth;

            if (!HasFloorAt(stepTo, targetDepth, targetLayerId))
            {
                continue;
            }

            // sourceFlags は GetCellAttributeFlagsAt から取得した 元 フラグ。後続の計算や参照に使う。
            const std::uint32_t sourceFlags = GetCellAttributeFlagsAt(stepFrom, sourceDepth, sourceLayer.id);
            // targetFlags は GetCellAttributeFlagsAt から取得した 対象 フラグ。後続処理を続けられるか判定するために使う。
            const std::uint32_t targetFlags = GetCellAttributeFlagsAt(stepTo, targetDepth, targetLayerId);

            if ((targetFlags & (NarakuMap::CellAttributeBlocked | NarakuMap::CellAttributeRemoved |
                NarakuMap::CellAttributeHole)) != 0u)
            {
                continue;
            }

            // 元 高さを用意する。
            // sourceHeight は GetGroundWorldY から取得した 元 高さ。後続の計算や参照に使う。
            const float sourceHeight = GetGroundWorldY(stepFrom, sourceDepth, sourceLayer.id);
            // targetHeight は GetGroundWorldY から取得した 対象 高さ。後続処理を続けられるか判定するために使う。
            const float targetHeight = GetGroundWorldY(stepTo, targetDepth, targetLayerId);
            // climbDelta は climb 差分を保持し、条件を満たすか判定するために使う。
            const float climbDelta = targetHeight - sourceHeight;
            // dropDelta は drop 差分を保持し、関連する処理で状態や値を参照するために使う。
            const float dropDelta = sourceHeight - targetHeight;
            // dropAllowed は dropAllowedのフラグ。条件分岐の切り替えに使う。
            const bool dropAllowed = ((sourceFlags | targetFlags) & NarakuMap::CellAttributeDropAllowed) != 0u;
            // cliffEdge は cliffEdgeのフラグ。条件分岐の切り替えに使う。
            const bool cliffEdge = ((sourceFlags | targetFlags) & NarakuMap::CellAttributeCliffEdge) != 0u;

            if (climbDelta > kMaxWalkClimbHeight + kSlopeHeightTolerance ||
                (dropDelta > kMaxWalkDropHeight + kSlopeHeightTolerance && !dropAllowed) ||
                (cliffEdge && dropDelta > kCliffEdgeBlockDropHeight + kSlopeHeightTolerance && !dropAllowed) ||
                IntersectsEnvironmentCollider(stepTo, targetHeight, characterRadius, characterHeight))
            {
                continue;
            }

            // out 対象 深度を更新する。
            outTargetDepth = targetDepth;
            outTargetLayerId = targetLayerId;
            return true;
        }

        return false;
    };

    // try Resolve Single ステップを用意する。
    // tryResolveSingleStep は try Resolve Single ステップを保持し、条件を満たすか判定するために使う。
    auto tryResolveSingleStep = [this, &currentDepth, &currentLayerId, &tryTraverseConnection, characterRadius, characterHeight](const Vec2& stepFrom, const Vec2& stepTo, Vec2& outResolved) -> bool
    {
        // targetDepth は 対象 深度を保持し、条件を満たすか判定するために使う。
        float targetDepth = currentDepth;
        // targetLayerId は 対象 レイヤー IDを保持し、条件を満たすか判定するために使う。
        int targetLayerId = currentLayerId;

        if (tryTraverseConnection(
            stepFrom,
            stepTo,
            currentDepth,
            currentLayerId,
            targetDepth,
            targetLayerId))
        {
            currentDepth = targetDepth;
            currentLayerId = targetLayerId;
            outResolved = stepTo;
            return true;
        }

        // 条件 (CanTraverseGround(stepFrom, stepTo, currentDepth, characterRadius, characterHeigh など を確認する。
        if (CanTraverseGround(stepFrom, stepTo, currentDepth, characterRadius, characterHeight, currentLayerId))
        {
            outResolved = stepTo;
            return true;
        }

        // xOnlyを用意する。
        // xOnly は X座標 Onlyを保持し、条件を満たすか判定するために使う。
        const Vec2 xOnly = { stepTo.x, stepFrom.y };
        targetDepth = currentDepth;
        targetLayerId = currentLayerId;

        if (tryTraverseConnection(stepFrom, xOnly, currentDepth, currentLayerId, targetDepth, targetLayerId))
        {
            currentDepth = targetDepth;
            currentLayerId = targetLayerId;
            outResolved = xOnly;
            return true;
        }

        if (CanTraverseGround(stepFrom, xOnly, currentDepth, characterRadius, characterHeight, currentLayerId))
        {
            outResolved = xOnly;
            return true;
        }

        // yOnlyを用意する。
        // yOnly は Y座標 Onlyを保持し、条件を満たすか判定するために使う。
        const Vec2 yOnly = { stepFrom.x, stepTo.y };
        targetDepth = currentDepth;
        targetLayerId = currentLayerId;

        if (tryTraverseConnection(stepFrom, yOnly, currentDepth, currentLayerId, targetDepth, targetLayerId))
        {
            currentDepth = targetDepth;
            currentLayerId = targetLayerId;
            outResolved = yOnly;
            return true;
        }

        if (CanTraverseGround(stepFrom, yOnly, currentDepth, characterRadius, characterHeight, currentLayerId))
        {
            outResolved = yOnly;
            return true;
        }

        // outResolvedを更新する。
        outResolved = stepFrom;
        return false;
    };

    // total 距離を用意する。
    // totalDistance は Distance から取得した total 距離。後続処理を続けられるか判定するために使う。
    const float totalDistance = Distance(from, to);

    if (totalDistance <= kSlopeMoveSampleStep)
    {
        // resolved は resolvedを保持し、条件を満たすか判定するために使う。
        Vec2 resolved = from;
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        const Vec2 result = tryResolveSingleStep(from, to, resolved) ? resolved : from;

        if (resolvedDepth != nullptr) *resolvedDepth = currentDepth;
        if (resolvedLayerId != nullptr) *resolvedLayerId = currentLayerId;
        return result;
    }

    // ステップ 件数を用意する。
    // stepCount は ステップ 件数を保持し、処理対象の数や範囲を決めるために使う。
    const int stepCount = std::max(1, static_cast<int>(std::ceil(totalDistance / kSlopeMoveSampleStep)));
    // delta は Sub から取得した 差分。Mul に渡すときに使う。
    const Vec2 delta = Sub(to, from);
    // current は 現在を保持し、処理結果として呼び出し元へ返す。
    Vec2 current = from;

    // stepIndexがstepCount以下の範囲を順に処理する。各回で 現在を更新する。
    // stepIndex は ステップ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int stepIndex = 1; stepIndex <= stepCount; ++stepIndex)
    {
        // t は tを保持し、条件を満たすか判定するために使う。
        const float t = static_cast<float>(stepIndex) / static_cast<float>(stepCount);
        // stepTarget は Add から取得した ステップ 対象。後続処理を続けられるか判定するために使う。
        const Vec2 stepTarget = Add(from, Mul(delta, t));
        // resolved は resolvedを保持し、条件を満たすか判定するために使う。
        Vec2 resolved = current;

        if (!tryResolveSingleStep(current, stepTarget, resolved))
        {
            break;
        }

        current = resolved;
    }

    // 条件 (resolvedDepth != nullptr) を確認する。
    if (resolvedDepth != nullptr) *resolvedDepth = currentDepth;
    if (resolvedLayerId != nullptr) *resolvedLayerId = currentLayerId;
    return current;
}

// Air_Moveを解決する。
SceneNaraku::Vec2 SceneNaraku::ResolveAirMove(
    const Vec2& from,
    const Vec2& to,
    float depth,
    int preferredLayerId) const
{
    // tryResolveSingleStep は try Resolve Single ステップを保持し、処理結果として呼び出し元へ返す。
    auto tryResolveSingleStep = [this, depth, preferredLayerId](const Vec2& stepFrom, const Vec2& stepTo, Vec2& outResolved) -> bool
    {
        if (CanTraverseAir(stepTo, depth, 0.30f, 1.40f, preferredLayerId))
        {
            outResolved = stepTo;
            return true;
        }

        // xOnlyを用意する。
        // xOnly は X座標 Onlyを保持し、条件を満たすか判定するために使う。
        const Vec2 xOnly = { stepTo.x, stepFrom.y };

        if (CanTraverseAir(xOnly, depth, 0.30f, 1.40f, preferredLayerId))
        {
            outResolved = xOnly;
            return true;
        }

        // yOnlyを用意する。
        // yOnly は Y座標 Onlyを保持し、条件を満たすか判定するために使う。
        const Vec2 yOnly = { stepFrom.x, stepTo.y };

        if (CanTraverseAir(yOnly, depth, 0.30f, 1.40f, preferredLayerId))
        {
            outResolved = yOnly;
            return true;
        }

        // outResolvedを更新する。
        outResolved = stepFrom;
        return false;
    };

    // total 距離を用意する。
    // totalDistance は Distance から取得した total 距離。後続処理を続けられるか判定するために使う。
    const float totalDistance = Distance(from, to);

    if (totalDistance <= kSlopeMoveSampleStep)
    {
        // resolved は resolvedを保持し、処理結果として呼び出し元へ返す。
        Vec2 resolved = from;
        return tryResolveSingleStep(from, to, resolved) ? resolved : from;
    }

    // ステップ 件数を用意する。
    // stepCount は ステップ 件数を保持し、処理対象の数や範囲を決めるために使う。
    const int stepCount = std::max(1, static_cast<int>(std::ceil(totalDistance / kSlopeMoveSampleStep)));
    // delta は Sub から取得した 差分。Mul に渡すときに使う。
    const Vec2 delta = Sub(to, from);
    // current は 現在を保持し、処理結果として呼び出し元へ返す。
    Vec2 current = from;

    // stepIndexがstepCount以下の範囲を順に処理する。各回で 現在を更新する。
    // stepIndex は ステップ インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int stepIndex = 1; stepIndex <= stepCount; ++stepIndex)
    {
        // t は tを保持し、Mul に渡すときに使う。
        const float t = static_cast<float>(stepIndex) / static_cast<float>(stepCount);
        // stepTarget は Add から取得した ステップ 対象。後続処理を続けられるか判定するために使う。
        const Vec2 stepTarget = Add(from, Mul(delta, t));
        // resolved は resolvedを保持し、処理結果として呼び出し元へ返す。
        Vec2 resolved = current;

        if (!tryResolveSingleStep(current, stepTarget, resolved))
        {
            break;
        }

        current = resolved;
    }

    return current;
}

// 地形 Downhill Directionを取得する。
SceneNaraku::Vec2 SceneNaraku::GetTerrainDownhillDirection(
    const Vec2& pos,
    float depth,
    int preferredLayerId) const
{
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexAt(pos, depth, 0.20f, preferredLayerId);

    if (layerIndex < 0 || layerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
    {
        return {};
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;
    // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
    float fracX = 0.0f;
    // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
    float fracZ = 0.0f;

    if (!TryGetLayerCellAt(layer, pos, cellX, cellZ, fracX, fracZ) || layer.cellSize <= 0.0f)
    {
        return {};
    }

    // h00を用意する。
    // h00 は GetVertexHeight から取得した h00。後続の計算や参照に使う。
    const float h00 = NarakuMap::GetVertexHeight(layer, cellX, cellZ);
    // h10 は GetVertexHeight から取得した h10。後続の計算や参照に使う。
    const float h10 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ);
    // h01 は GetVertexHeight から取得した h01。後続の計算や参照に使う。
    const float h01 = NarakuMap::GetVertexHeight(layer, cellX, cellZ + 1);
    // h11 は GetVertexHeight から取得した h11。後続の計算や参照に使う。
    const float h11 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ + 1);
    // riseX は rise X座標を保持し、処理結果として呼び出し元へ返す。
    const float riseX = ((h10 - h00) * (1.0f - fracZ) + (h11 - h01) * fracZ) / layer.cellSize;
    // riseZ は rise Z座標を保持し、処理結果として呼び出し元へ返す。
    const float riseZ = ((h01 - h00) * (1.0f - fracX) + (h11 - h10) * fracX) / layer.cellSize;

    if (std::sqrt(riseX * riseX + riseZ * riseZ) <= kSlopeHeightTolerance)
    {
        return {};
    }

    return Normalize({ -riseX, -riseZ });
}

// RestorePlayerToSafeGround の条件を判定して結果を返す。
bool SceneNaraku::RestorePlayerToSafeGround()
{
    if (!m_player.hasSafeGroundPos)
    {
        return false;
    }

    // m_player.posを更新する。
    m_player.pos = m_player.lastSafeGroundPos;
    m_player.depth = m_player.lastSafeGroundDepth;
    m_player.floorLayerId = m_player.lastSafeGroundLayerId;
    m_player.grounded = true;
    m_player.onRope = false;
    m_activeRope = -1;
    m_player.airTime = 0.0f;
    m_player.verticalSpeed = 0.0f;
    m_player.feetWorldY = GetGroundWorldY(
        m_player.pos, m_player.depth, m_player.floorLayerId);
    m_player.peakFeetWorldY = m_player.feetWorldY;
    m_player.landingRecoveryTimer = 0.0f;
    m_player.blockedCellAirTime = 0.0f;
    m_player.blockedCellVelocity = {};
    return true;
}

// Nearest ロープ インデックスを検索する。
int SceneNaraku::FindNearestRopeIndex(float range) const
{
    // 近いロープを選ぶため、現在の最短距離を範囲上限から始めます。
    float bestDistance = range;

    // 見つかったロープ番号です。未発見なら -1 のままにします。
    int bestIndex = -1;

    // 全ロープを調べ、範囲内で一番近いものを探します。
    for (int i = 0; i < static_cast<int>(m_ropePoints.size()); ++i)
    {
        const RopePoint& rope = m_ropePoints[i];
        // topDistance は top 距離を保持し、関連する処理で状態や値を参照するために使う。
        const float topDistance = std::fabs(m_player.depth - rope.topDepth) <= 0.35f ? Distance(m_player.pos, rope.topPos) : range + 1.0f;
        // bottomDistance は bottom 距離を保持し、関連する処理で状態や値を参照するために使う。
        const float bottomDistance = std::fabs(m_player.depth - rope.bottomDepth) <= 0.35f ? Distance(m_player.pos, rope.bottomPos) : range + 1.0f;
        // d は dを保持し、条件を満たすか判定するために使う。
        const float d = std::min(topDistance, bottomDistance);

        // 現在の候補より近ければ採用します。
        if (d <= bestDistance)
        {
            bestDistance = d;
            bestIndex = i;
        }
    }

    // 範囲内にロープがなければ -1 を返します。
    return bestIndex;
}

// Falling ロープ インデックスを検索する。
int SceneNaraku::FindFallingRopeIndex(float radius, float& outProgress) const
{
    outProgress = 0.0f;
    // radiusSq は 半径 Sqを保持し、関連する処理で状態や値を参照するために使う。
    const float radiusSq = radius * radius;
    // bestDistanceSq は best 距離 Sqを保持し、条件を満たすか判定するために使う。
    float bestDistanceSq = radiusSq;
    // bestIndex は best インデックスを保持し、一覧から対象を特定するために使う。
    int bestIndex = -1;

    // プレイヤー Xを用意する。
    // playerX は プレイヤー X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float playerX = m_player.pos.x;
    // playerY は プレイヤー Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float playerY = m_player.feetWorldY + kRopePlayerHangOffset;
    // playerZ は プレイヤー Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float playerZ = m_player.pos.y;

    // iがstatic_cast<int>(m_ropePoints.size())未満の範囲を順に処理する。各回で 進行状況を更新する。best 距離 Sqを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (int i = 0; i < static_cast<int>(m_ropePoints.size()); ++i)
    {
        const RopePoint& rope = m_ropePoints[i];
        // traversal は GetRopeTraversalEndpoints から取得した traversal。後続の計算や参照に使う。
        const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(rope);
        // segmentX は segment X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float segmentX = traversal.bottomPosition.x - traversal.topPosition.x;
        // segmentY は segment Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float segmentY = traversal.bottomWorldY - traversal.topWorldY;
        // segmentZ は segment Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float segmentZ = traversal.bottomPosition.y - traversal.topPosition.y;
        // segmentLengthSq は segment 長さ Sqを保持し、条件を満たすか判定するために使う。
        const float segmentLengthSq = segmentX * segmentX + segmentY * segmentY + segmentZ * segmentZ;

        // 進行状況を用意する。
        // progress は 進捗を作業値として保持し、処理中に更新する。
        float progress = 0.0f;

        if (segmentLengthSq > 0.000001f)
        {
            // playerFromTopX は プレイヤー From Top X座標を保持し、関連する処理で状態や値を参照するために使う。
            const float playerFromTopX = playerX - traversal.topPosition.x;
            // playerFromTopY は プレイヤー From Top Y座標を保持し、関連する処理で状態や値を参照するために使う。
            const float playerFromTopY = playerY - traversal.topWorldY;
            // playerFromTopZ は プレイヤー From Top Z座標を保持し、関連する処理で状態や値を参照するために使う。
            const float playerFromTopZ = playerZ - traversal.topPosition.y;
            progress = std::max(0.0f, std::min(1.0f,
                (playerFromTopX * segmentX + playerFromTopY * segmentY + playerFromTopZ * segmentZ) / segmentLengthSq));
        }

        // closestXを用意する。
        // closestX は closest X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestX = traversal.topPosition.x + segmentX * progress;
        // closestY は closest Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestY = traversal.topWorldY + segmentY * progress;
        // closestZ は closest Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float closestZ = traversal.topPosition.y + segmentZ * progress;
        // distanceX は 距離 X座標を保持し、関連する処理で状態や値を参照するために使う。
        const float distanceX = playerX - closestX;
        // distanceY は 距離 Y座標を保持し、関連する処理で状態や値を参照するために使う。
        const float distanceY = playerY - closestY;
        // distanceZ は 距離 Z座標を保持し、関連する処理で状態や値を参照するために使う。
        const float distanceZ = playerZ - closestZ;
        // distanceSq は 距離 Sqを保持し、条件を満たすか判定するために使う。
        const float distanceSq = distanceX * distanceX + distanceY * distanceY + distanceZ * distanceZ;

        // 条件 (distanceSq <= bestDistanceSq) を確認する。
        if (distanceSq <= bestDistanceSq)
        {
            bestDistanceSq = distanceSq;
            bestIndex = i;
            outProgress = progress;
        }
    }

    // best インデックスを返す。
    return bestIndex;
}

// Leave ロープ Sideの条件を満たす場合に処理する。
bool SceneNaraku::TryLeaveRopeSide(int ropeIndex, float leaveSign, const Vec2& cameraRight)
{
    // 無効なロープ番号なら何もしません。
    if (ropeIndex < 0 || ropeIndex >= static_cast<int>(m_ropePoints.size()))
    {
        return false;
    }

    // 対象ロープを取得します。
    const RopePoint& rope = m_ropePoints[ropeIndex];

    // ロープ Posを用意する。
    // ropePos は GetRopePosition から取得した ロープ 位置。後続処理を続けられるか判定するために使う。
    const Vec2 ropePos = GetRopePosition(ropeIndex, m_ropeProgress);
    // leavePos は Add から取得した leave 位置。後続処理を続けられるか判定するために使う。
    const Vec2 leavePos = Add(ropePos, Mul(cameraRight, leaveSign * 0.80f));

    // 候補位置に床があり、地形条件も満たすならそこへ降ります。
    if (CanTraverseGround(
        ropePos,
        leavePos,
        m_player.depth,
        0.30f,
        1.40f,
        m_player.floorLayerId))
    {
        m_player.pos = leavePos;
        m_player.onRope = false;
        m_activeRope = -1;
        m_player.grounded = true;
        m_player.verticalSpeed = 0.0f;
        m_player.airTime = 0.0f;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.peakFeetWorldY = m_player.feetWorldY;
        m_player.landingRecoveryTimer = 0.0f;
        AddMessage(u8"ロープを離しました。");
        return true;
    }

    // 深度が端にかなり近い場合は端深度へ吸着して、降りられるかをもう一度試します。
    const bool useBottom = m_ropeProgress >= 0.5f;
    // endpointDepth は endpoint 深度を保持し、条件を満たすか判定するために使う。
    const float endpointDepth = useBottom ? rope.bottomDepth : rope.topDepth;
    // endpointPos は endpoint 位置を保持し、条件を満たすか判定するために使う。
    const Vec2 endpointPos = useBottom ? rope.bottomPos : rope.topPos;
    // endpointLayerId は endpoint レイヤー IDを保持し、条件を満たすか判定するために使う。
    const int endpointLayerId = useBottom ? rope.bottomLayerId : rope.topLayerId;
    // endpointLeavePos は Add から取得した endpoint Leave 位置。後続処理を続けられるか判定するために使う。
    const Vec2 endpointLeavePos = Add(endpointPos, Mul(cameraRight, leaveSign * 0.80f));

    if ((m_ropeProgress <= 0.05f || m_ropeProgress >= 0.95f) && CanTraverseGround(
        endpointPos,
        endpointLeavePos,
        endpointDepth,
        0.30f,
        1.40f,
        endpointLayerId))
    {
        m_player.depth = endpointDepth;
        m_player.floorLayerId = endpointLayerId;
        m_player.pos = endpointLeavePos;
        m_player.onRope = false;
        m_activeRope = -1;
        m_player.grounded = true;
        m_player.verticalSpeed = 0.0f;
        m_player.airTime = 0.0f;
        m_player.feetWorldY = GetGroundWorldY(
            m_player.pos, m_player.depth, m_player.floorLayerId);
        m_player.peakFeetWorldY = m_player.feetWorldY;
        m_player.landingRecoveryTimer = 0.0f;
        AddMessage(u8"ロープを離しました。");
        return true;
    }

    // 周囲に足場がない場合はロープから離れません。
    return false;
}

// Messageを加える。
void SceneNaraku::AddMessage(const std::string& message)
{
    // 新しいログを末尾に追加します。
    m_messages.push_back(message);

    // ログが増えすぎないよう古いものを削除します。
    if (m_messages.size() > 24) m_messages.erase(m_messages.begin());
}

// 中心 Notificationを更新する。中心 Notification タイマーを更新する。
void SceneNaraku::ShowCenterNotification(const std::string& message)
{
    m_centerNotification = message;
    m_centerNotificationTimer = 1.5f;
}

// point.discoveredを更新する。Messageを加える。
void SceneNaraku::DiscoverNearbyMiningPoints()
{
    // すべての採掘ポイントを確認します。
    for (MiningPoint& point : m_miningPoints)
    {
        // 未発見かつプレイヤーが近いポイントだけ発見済みにします。
        if (!point.discovered && std::fabs(m_player.depth - point.depth) <= 0.35f && IsNear(m_player.pos, point.pos, kDiscoverRange))
        {
            // 採掘ポイントを発見済みにします。
            point.discovered = true;

            // HUDログに発見を出します。
            AddMessage(u8"採掘ポイントを発見しました。");
        }
    }

    // m_fishingPointsの要素数分を順に処理する。各回で point.discoveredを更新する。Messageを加える。
    for (FishingPoint& point : m_fishingPoints)
    {
        if (!point.discovered && std::fabs(m_player.depth - point.depth) <= 0.35f &&
            IsNear(m_player.pos, point.pos, kDiscoveryRange))
        {
            point.discovered = true;
            AddMessage(u8"釣り地点を発見しました。");
        }
    }
}

// push_backを処理する。eraseを処理する。
void SceneNaraku::DropInventoryItem(int index)
{
    // 範囲外の番号なら何もしません。
    if (index < 0 || index >= static_cast<int>(m_inventory.size())) return;

    // 選択旧器を現在位置の地面旧器として追加します。
    m_groundRelics.push_back({ m_inventory[index], m_player.pos,
        m_webTerrainTrial ? m_player.feetWorldY : m_player.depth, true, -1 });

    // 所持品から選択旧器を削除します。
    m_inventory.erase(m_inventory.begin() + index);

    // HUDログに捨てたことを出します。
    AddMessage(u8"旧器を捨てました。");
}

// Pin_Atを切り替える。
void SceneNaraku::TogglePinAt(const Vec2& worldPos)
{
    // 既存ピンの近くなら削除扱いにします。
    for (int i = 0; i < static_cast<int>(m_pins.size()); ++i)
    {
        // クリック位置から1m以内のピンを削除対象にします。
        if (Distance(m_pins[i], worldPos) <= 1.0f)
        {
            // 対象ピンを削除します。
            m_pins.erase(m_pins.begin() + i);

            if (m_overlayReturnMode == Mode::Surface) m_surfacePins = m_pins;

            // HUDログに削除を出します。
            AddMessage(u8"ピンを削除しました。");
            SaveProgress();

            // 削除したので追加処理は行いません。
            return;
        }
    }

    // 近くにピンがなければ新しいピンを追加します。
    m_pins.push_back(worldPos);

    if (m_overlayReturnMode == Mode::Surface) m_surfacePins = m_pins;

    // HUDログに追加を出します。
    AddMessage(u8"ピンを設置しました。");
    SaveProgress();
}

// scaleXを更新する。scaleYを更新する。
SceneNaraku::Vec2 SceneNaraku::ScreenToWorld(const Vec2& canvasPos, const Vec2& canvasSize, const Vec2& mousePos, float zoom, const Vec2& focusPos) const
{
    // scaleX は 倍率 X座標を保持し、条件を満たすか判定するために使う。
    float scaleX = (canvasSize.x / (m_worldHalfSize * 2.0f)) * zoom;
    // scaleY は 倍率 Y座標を保持し、条件を満たすか判定するために使う。
    float scaleY = (canvasSize.y / (m_worldHalfSize * 2.0f)) * zoom;

    // 条件 (std::fabs(scaleX) < 0.001f) を確認する。
    if (std::fabs(scaleX) < 0.001f) scaleX = 1.0f;
    if (std::fabs(scaleY) < 0.001f) scaleY = 1.0f;

    // 中心 Xを用意する。
    // centerX は 中心 X座標を保持し、関連する処理で状態や値を参照するために使う。
    float centerX = canvasPos.x + canvasSize.x * 0.5f;
    // centerY は 中心 Y座標を保持し、関連する処理で状態や値を参照するために使う。
    float centerY = canvasPos.y + canvasSize.y * 0.5f;

    // dxを用意する。
    // dx は dxを保持し、処理結果として呼び出し元へ返す。
    float dx = (mousePos.x - centerX) / scaleX;
    // dy は dyを保持し、処理結果として呼び出し元へ返す。
    float dy = (centerY - mousePos.y) / scaleY;

    // { focusPos.x + dx, focusPos.y + dy }を返す。
    return { focusPos.x + dx, focusPos.y + dy };
}

// ワールド To Canvasを処理する。
SceneNaraku::Vec2 SceneNaraku::WorldToCanvas(const Vec2& canvasPos, const Vec2& canvasSize, const Vec2& worldPos, float zoom, const Vec2& focusPos) const
{
    // scaleX は 倍率 X座標を保持し、処理結果として呼び出し元へ返す。
    float scaleX = (canvasSize.x / (m_worldHalfSize * 2.0f)) * zoom;
    // scaleY は 倍率 Y座標を保持し、処理結果として呼び出し元へ返す。
    float scaleY = (canvasSize.y / (m_worldHalfSize * 2.0f)) * zoom;

    // 中心 Xを用意する。
    // centerX は 中心 X座標を保持し、処理結果として呼び出し元へ返す。
    float centerX = canvasPos.x + canvasSize.x * 0.5f;
    // centerY は 中心 Y座標を保持し、処理結果として呼び出し元へ返す。
    float centerY = canvasPos.y + canvasSize.y * 0.5f;

    // dxを用意する。
    // dx は dxを保持し、処理結果として呼び出し元へ返す。
    float dx = worldPos.x - focusPos.x;
    // dy は dyを保持し、処理結果として呼び出し元へ返す。
    float dy = worldPos.y - focusPos.y;

    // { centerX + dx * scaleX, centerY - dy * scaleY }を返す。
    return { centerX + dx * scaleX, centerY - dy * scaleY };
}

// レイヤー インデックス By 深度を検索する。
int SceneNaraku::FindLayerIndexByDepth(float depth, float tolerance) const
{
    // iがstatic_cast<int>(m_runtimeMap.terrainLayers.size())未満の範囲を順に処理する。
    for (int i = 0; i < static_cast<int>(m_runtimeMap.terrainLayers.size()); ++i)
    {
        if (std::fabs(m_runtimeMap.terrainLayers[i].layerDepth - depth) <= tolerance)
        {
            return i;
        }
    }

    return -1;
}

// レイヤー インデックス Atを検索する。
int SceneNaraku::FindLayerIndexAt(
    const Vec2& pos,
    float depth,
    float tolerance,
    int preferredLayerId) const
{
    if (preferredLayerId >= 0)
    {
        // preferredIndex は preferred インデックスを保持し、配列や一覧の参照位置を指定する。
        const int preferredIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, preferredLayerId);

        if (preferredIndex >= 0 && preferredIndex < static_cast<int>(m_runtimeMap.terrainLayers.size()))
        {
            const NarakuMap::TerrainLayer& preferredLayer =
                m_runtimeMap.terrainLayers[static_cast<std::size_t>(preferredIndex)];
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = -1;
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = -1;
            // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
            float fracX = 0.0f;
            // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
            float fracZ = 0.0f;

            if (std::fabs(preferredLayer.layerDepth - depth) <= tolerance &&
                TryGetLayerCellAt(preferredLayer, pos, cellX, cellZ, fracX, fracZ))
            {
                return preferredIndex;
            }

            return -1;
        }
    }

    // iがstatic_cast<int>(m_runtimeMap.terrainLayers.size())未満の範囲を順に処理する。
    for (int i = 0; i < static_cast<int>(m_runtimeMap.terrainLayers.size()); ++i)
    {
        const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[i];

        if (std::fabs(layer.layerDepth - depth) > tolerance)
        {
            continue;
        }

        // セル Xを用意する。
        // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
        int cellX = -1;
        // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
        int cellZ = -1;
        // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
        float fracX = 0.0f;
        // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
        float fracZ = 0.0f;

        if (TryGetLayerCellAt(layer, pos, cellX, cellZ, fracX, fracZ))
        {
            return i;
        }
    }

    // -1を返す。
    return -1;
}

// Get レイヤー セル Atの条件を満たす場合に処理する。
bool SceneNaraku::TryGetLayerCellAt(const NarakuMap::TerrainLayer& layer, const Vec2& pos, int& outCellX, int& outCellZ, float& outFracX, float& outFracZ) const
{
    if (layer.gridWidth < 2 || layer.gridHeight < 2 || layer.cellSize <= 0.0f)
    {
        return false;
    }

    // 最小 Xを用意する。
    // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minX = layer.center.x - (static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f);
    // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minZ = layer.center.z - (static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f);
    // localX は local X座標を保持し、条件を満たすか判定するために使う。
    const float localX = (pos.x - minX) / layer.cellSize;
    // localZ は local Z座標を保持し、条件を満たすか判定するために使う。
    const float localZ = (pos.y - minZ) / layer.cellSize;

    if (localX < 0.0f || localZ < 0.0f || localX > static_cast<float>(layer.gridWidth - 1) || localZ > static_cast<float>(layer.gridHeight - 1))
    {
        return false;
    }

    // out セル Xを更新する。
    outCellX = static_cast<int>(std::floor(localX));
    outCellZ = static_cast<int>(std::floor(localZ));
    outCellX = std::max(0, std::min(outCellX, layer.gridWidth - 2));
    outCellZ = std::max(0, std::min(outCellZ, layer.gridHeight - 2));
    outFracX = std::max(0.0f, std::min(localX - static_cast<float>(outCellX), 1.0f));
    outFracZ = std::max(0.0f, std::min(localZ - static_cast<float>(outCellZ), 1.0f));
    return true;
}

// 地形 高さ オフセット Atの指定位置の値を取得する。
float SceneNaraku::SampleTerrainHeightOffsetAt(
    const Vec2& pos,
    float depth,
    int preferredLayerId) const
{
    if (m_webTerrainTrial)
    {
        // height は 高さを保持し、処理結果として呼び出し元へ返す。
        float height = 0;
        m_webTerrainCollision.FindFloor(pos.x, pos.y, m_player.feetWorldY + 0.45f, height);
        return height;
    }

    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexAt(pos, depth, 0.20f, preferredLayerId);

    if (layerIndex < 0 || layerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
    {
        return 0.0f;
    }

    // & layerを用意する。
    const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[layerIndex];
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;
    // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
    float fracX = 0.0f;
    // fracZ は frac Z座標を保持し、処理結果として呼び出し元へ返す。
    float fracZ = 0.0f;

    if (!TryGetLayerCellAt(layer, pos, cellX, cellZ, fracX, fracZ))
    {
        return 0.0f;
    }

    // h00を用意する。
    // h00 は GetVertexHeight から取得した h00。後続の計算や参照に使う。
    const float h00 = NarakuMap::GetVertexHeight(layer, cellX, cellZ);
    // h10 は GetVertexHeight から取得した h10。後続の計算や参照に使う。
    const float h10 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ);
    // h01 は GetVertexHeight から取得した h01。後続の計算や参照に使う。
    const float h01 = NarakuMap::GetVertexHeight(layer, cellX, cellZ + 1);
    // h11 は GetVertexHeight から取得した h11。後続の計算や参照に使う。
    const float h11 = NarakuMap::GetVertexHeight(layer, cellX + 1, cellZ + 1);
    // hx0 は hx0を保持し、処理結果として呼び出し元へ返す。
    const float hx0 = h00 + (h10 - h00) * fracX;
    // hx1 は hx1を保持し、処理結果として呼び出し元へ返す。
    const float hx1 = h01 + (h11 - h01) * fracX;
    return hx0 + (hx1 - hx0) * fracZ;
}

// Ground ワールド Yを取得する。
float SceneNaraku::GetGroundWorldY(
    const Vec2& pos,
    float depth,
    int preferredLayerId) const
{
    // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int layerIndex = FindLayerIndexAt(pos, depth, 0.20f, preferredLayerId);
    // baseWorldY は base World Y座標を保持し、処理結果として呼び出し元へ返す。
    const float baseWorldY = layerIndex >= 0 ? m_runtimeMap.terrainLayers[static_cast<size_t>(layerIndex)].baseWorldY : 0.0f;
    return baseWorldY + SampleTerrainHeightOffsetAt(pos, depth, preferredLayerId);
}

// プレイヤー Airborne オフセットを取得する。
float SceneNaraku::GetPlayerAirborneOffset() const
{
    if (m_player.grounded || m_player.onRope)
    {
        return 0.0f;
    }

    // std::max(0.0f, m_player.feetWorldY - GetGroundWorldY(m_player.pos, m_player.depth, などを返す。
    return std::max(0.0f, m_player.feetWorldY -
        GetGroundWorldY(m_player.pos, m_player.depth, m_player.floorLayerId));
}

// ロープ Traversal Endpointsを取得する。
SceneNaraku::RopeTraversalEndpoints SceneNaraku::GetRopeTraversalEndpoints(const RopePoint& rope) const
{
    // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
    RopeTraversalEndpoints result = {};
    result.supportPosition = rope.topPos;
    result.supportGroundWorldY = GetGroundWorldY(
        rope.topPos, rope.topDepth, rope.topLayerId);
    result.topPosition = rope.topPos;
    result.topWorldY = result.supportGroundWorldY;
    result.bottomPosition = rope.bottomPos;
    result.bottomWorldY = GetGroundWorldY(
        rope.bottomPos, rope.bottomDepth, rope.bottomLayerId);

    // 条件 (m_ropeSupportModel == nullptr) を確認する。
    if (m_ropeSupportModel == nullptr)
    {
        return result;
    }

    // descentDirectionを用意する。
    // descentDirection は Normalize から取得した descent 方向。後続処理を続けられるか判定するために使う。
    Vec2 descentDirection = Normalize(Sub(rope.bottomPos, rope.topPos));

    if (Distance({}, descentDirection) <= 0.001f)
    {
        descentDirection = { 0.0f, 1.0f };
    }

    // top レイヤー インデックスを用意する。
    // topLayerIndex は top レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
    const int topLayerIndex = FindLayerIndexAt(
        rope.topPos, rope.topDepth, 0.20f, rope.topLayerId);
    if (topLayerIndex < 0 || topLayerIndex >= static_cast<int>(m_runtimeMap.terrainLayers.size()))
    {
        return result;
    }

    // & topLayerを用意する。
    const NarakuMap::TerrainLayer& topLayer =
        m_runtimeMap.terrainLayers[static_cast<std::size_t>(topLayerIndex)];
    // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
    int cellX = -1;
    // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
    int cellZ = -1;
    // fracX は frac X座標を保持し、条件を満たすか判定するために使う。
    float fracX = 0.0f;
    // fracZ は frac Z座標を保持し、条件を満たすか判定するために使う。
    float fracZ = 0.0f;

    if (!TryGetLayerCellAt(topLayer, rope.topPos, cellX, cellZ, fracX, fracZ))
    {
        return result;
    }

    // 最小 Xを用意する。
    // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minX = topLayer.center.x -
        static_cast<float>(topLayer.gridWidth - 1) * topLayer.cellSize * 0.5f;
    // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minZ = topLayer.center.z -
        static_cast<float>(topLayer.gridHeight - 1) * topLayer.cellSize * 0.5f;
    result.supportPosition = {
        minX + (static_cast<float>(cellX) + 0.5f) * topLayer.cellSize,
        minZ + (static_cast<float>(cellZ) + 0.5f) * topLayer.cellSize };
    result.supportGroundWorldY = GetGroundWorldY(
        result.supportPosition, rope.topDepth, rope.topLayerId);

    // directionMaximumを用意する。
    // directionMaximum は 方向 最大を保持し、関連する処理で状態や値を参照するために使う。
    const float directionMaximum = std::max(
        std::fabs(descentDirection.x),
        std::fabs(descentDirection.y));
    // outsideDistance は outside 距離を保持し、Mul に渡すときに使う。
    const float outsideDistance = topLayer.cellSize * 0.5f /
        std::max(0.001f, directionMaximum) + kRopeVisualDiameter * 0.5f;
    result.topPosition = Add(result.supportPosition, Mul(descentDirection, outsideDistance));
    result.topWorldY = result.supportGroundWorldY + kRopeAnchorHeight;
    return result;
}

// ロープ 位置を取得する。
SceneNaraku::Vec2 SceneNaraku::GetRopePosition(int ropeIndex, float progress) const
{
    if (ropeIndex < 0 || ropeIndex >= static_cast<int>(m_ropePoints.size()))
    {
        return m_player.pos;
    }

    // traversalを用意する。
    // traversal は GetRopeTraversalEndpoints から取得した traversal。処理結果として呼び出し元に返す。
    const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(m_ropePoints[ropeIndex]);
    // t は tを保持し、処理結果として呼び出し元へ返す。
    const float t = std::max(0.0f, std::min(progress, 1.0f));
    return {
        traversal.topPosition.x + (traversal.bottomPosition.x - traversal.topPosition.x) * t,
        traversal.topPosition.y + (traversal.bottomPosition.y - traversal.topPosition.y) * t };
}

// ロープ ワールド Yを取得する。
float SceneNaraku::GetRopeWorldY(int ropeIndex, float progress) const
{
    if (ropeIndex < 0 || ropeIndex >= static_cast<int>(m_ropePoints.size()))
    {
        return GetGroundWorldY(m_player.pos, m_player.depth, m_player.floorLayerId);
    }

    // traversalを用意する。
    // traversal は GetRopeTraversalEndpoints から取得した traversal。処理結果として呼び出し元に返す。
    const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(m_ropePoints[ropeIndex]);
    // t は tを保持し、処理結果として呼び出し元へ返す。
    const float t = std::max(0.0f, std::min(progress, 1.0f));
    return traversal.topWorldY + (traversal.bottomWorldY - traversal.topWorldY) * t;
}

// ロープ プレイヤー Feet ワールド Yを取得する。
float SceneNaraku::GetRopePlayerFeetWorldY(int ropeIndex, float progress) const
{
    return GetRopeWorldY(ropeIndex, progress) - kRopePlayerHangOffset;
}

// Bottom ロープ Grab 進行状況を取得する。
float SceneNaraku::GetBottomRopeGrabProgress(int ropeIndex) const
{
    if (ropeIndex < 0 || ropeIndex >= static_cast<int>(m_ropePoints.size()))
    {
        return 1.0f;
    }

    // & ropeを用意する。
    const RopePoint& rope = m_ropePoints[ropeIndex];
    // traversal は GetRopeTraversalEndpoints から取得した traversal。後続の計算や参照に使う。
    const RopeTraversalEndpoints traversal = GetRopeTraversalEndpoints(rope);
    // targetFeetWorldY は 対象 Feet World Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float targetFeetWorldY = GetGroundWorldY(
        rope.bottomPos, rope.bottomDepth, rope.bottomLayerId) +
        kBottomRopeGrabClearance;
    // targetGrabWorldY は 対象 Grab World Y座標を保持し、関連する処理で状態や値を参照するために使う。
    const float targetGrabWorldY = targetFeetWorldY + kRopePlayerHangOffset;
    // verticalDelta は vertical 差分を保持し、処理結果として呼び出し元へ返す。
    const float verticalDelta = traversal.bottomWorldY - traversal.topWorldY;

    if (std::fabs(verticalDelta) <= 0.0001f)
    {
        return 1.0f;
    }

    // std::max(0.0f, std::min(1.0f, (targetGrabWorldY - traversal.topWorldY) / verticalD などを返す。
    return std::max(0.0f, std::min(1.0f,
        (targetGrabWorldY - traversal.topWorldY) / verticalDelta));
}
// 地形 頂点 World3 Dを取得する。
DirectX::XMFLOAT3 SceneNaraku::GetTerrainVertexWorld3D(const NarakuMap::TerrainLayer& layer, int gridX, int gridZ, float heightOffset) const
{
    // minX は 最小 X座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minX = layer.center.x - (static_cast<float>(layer.gridWidth - 1) * layer.cellSize * 0.5f);
    // minZ は 最小 Z座標を保持し、関連する処理で状態や値を参照するために使う。
    const float minZ = layer.center.z - (static_cast<float>(layer.gridHeight - 1) * layer.cellSize * 0.5f);
    // x は X座標を保持し、処理結果として呼び出し元へ返す。
    const float x = minX + static_cast<float>(gridX) * layer.cellSize;
    // z は Z座標を保持し、処理結果として呼び出し元へ返す。
    const float z = minZ + static_cast<float>(gridZ) * layer.cellSize;
    // terrainHeight は GetVertexHeight から取得した 地形 高さ。処理結果として呼び出し元に返す。
    const float terrainHeight = NarakuMap::GetVertexHeight(layer, gridX, gridZ);
    return { x, layer.baseWorldY + terrainHeight + heightOffset, z };
}

// 地形 頂点 法線を取得する。
DirectX::XMFLOAT3 SceneNaraku::GetTerrainVertexNormal(
    const NarakuMap::TerrainLayer& layer, int gridX, int gridZ) const
{
    using namespace DirectX;

    // leftXを用意する。
    // leftX は left X座標を保持し、GetTerrainVertexWorld3D に渡すときに使う。
    const int leftX = std::max(0, gridX - 1);
    // rightX は right X座標を保持し、GetTerrainVertexWorld3D に渡すときに使う。
    const int rightX = std::min(layer.gridWidth - 1, gridX + 1);
    // nearZ は near Z座標を保持し、GetTerrainVertexWorld3D に渡すときに使う。
    const int nearZ = std::max(0, gridZ - 1);
    // farZ は far Z座標を保持し、GetTerrainVertexWorld3D に渡すときに使う。
    const int farZ = std::min(layer.gridHeight - 1, gridZ + 1);
    // left は GetTerrainVertexWorld3D から取得した left。XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 left = GetTerrainVertexWorld3D(layer, leftX, gridZ);
    // right は GetTerrainVertexWorld3D から取得した right。XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 right = GetTerrainVertexWorld3D(layer, rightX, gridZ);
    // nearPoint は GetTerrainVertexWorld3D から取得した near 地点。XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 nearPoint = GetTerrainVertexWorld3D(layer, gridX, nearZ);
    // farPoint は GetTerrainVertexWorld3D から取得した far 地点。XMLoadFloat3 に渡すときに使う。
    const XMFLOAT3 farPoint = GetTerrainVertexWorld3D(layer, gridX, farZ);

    // tangentXを用意する。
    // tangentX は XMVectorSubtract から取得した tangent X座標。XMVector3Cross に渡すときに使う。
    const XMVECTOR tangentX = XMVectorSubtract(XMLoadFloat3(&right), XMLoadFloat3(&left));
    // tangentZ は XMVectorSubtract から取得した tangent Z座標。XMVector3Cross に渡すときに使う。
    const XMVECTOR tangentZ = XMVectorSubtract(XMLoadFloat3(&farPoint), XMLoadFloat3(&nearPoint));
    // normalVector は XMVector3Cross から取得した 法線 Vector。後続処理を続けられるか判定するために使う。
    XMVECTOR normalVector = XMVector3Cross(tangentZ, tangentX);

    if (XMVectorGetX(XMVector3LengthSq(normalVector)) <= 0.000001f)
    {
        normalVector = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    }
    else
    {
        normalVector = XMVector3Normalize(normalVector);
    }

    // 法線を用意する。
    // normal は 法線を保持し、処理結果として呼び出し元へ返す。
    XMFLOAT3 normal = {};
    XMStoreFloat3(&normal, normalVector);

    if (normal.y < 0.0f)
    {
        normal.x = -normal.x;
        normal.y = -normal.y;
        normal.z = -normal.z;
    }

    return normal;
}

// World3_Dへ変換する。
DirectX::XMFLOAT3 SceneNaraku::ToWorld3D(const Vec2& pos, float depth, float heightOffset) const
{
    // terrainHeight は SampleTerrainHeightOffsetAt から取得した 地形 高さ。処理結果として呼び出し元に返す。
    const float terrainHeight = SampleTerrainHeightOffsetAt(pos, depth);
    return { pos.x, terrainHeight + heightOffset - depth * 0.35f, pos.y };
}

// デバッグ Box3 Dを描画する。
void SceneNaraku::DrawDebugBox3D(const DirectX::XMFLOAT3& pos, const DirectX::XMFLOAT3& scale, float yawRad) const
{
    using namespace DirectX;

    // 指定サイズへ拡大する行列を作ります。
    const XMMATRIX scaling = XMMatrixScaling(scale.x, scale.y, scale.z);

    // Y軸回転で向きを調整する行列を作ります。
    const XMMATRIX rotation = XMMatrixRotationY(yawRad);

    // 指定位置へ移動する行列を作ります。
    const XMMATRIX translation = XMMatrixTranslation(pos.x, pos.y, pos.z);

    // 拡大、回転、移動の順でワールド行列を組み立てます。
    const XMMATRIX worldMatrix = scaling * rotation * translation;

    // 既存Geometoryは行列を転置して渡す前提なので、ワールド行列も転置して保存します。
    XMFLOAT4X4 world;
    XMStoreFloat4x4(&world, XMMatrixTranspose(worldMatrix));
    Geometory::SetWorld(world);

    // デバッグ箱を描画します。
    Geometory::DrawBox();
}

// デバッグ Sphere3 Dを描画する。
void SceneNaraku::DrawDebugSphere3D(const DirectX::XMFLOAT3& pos, float radius) const
{
    using namespace DirectX;

    // 半径をXYZ同じ倍率として扱い、球サイズを調整します。
    const XMMATRIX scaling = XMMatrixScaling(radius, radius, radius);

    // 指定位置へ移動する行列を作ります。
    const XMMATRIX translation = XMMatrixTranslation(pos.x, pos.y, pos.z);

    // 拡大してから移動するワールド行列を組み立てます。
    const XMMATRIX worldMatrix = scaling * translation;

    // 既存Geometoryは行列を転置して渡す前提なので、ワールド行列も転置して保存します。
    XMFLOAT4X4 world;
    XMStoreFloat4x4(&world, XMMatrixTranspose(worldMatrix));
    Geometory::SetWorld(world);

    // デバッグ球を描画します。
    Geometory::DrawSphere();
}

// projectedYを更新する。
SceneNaraku::Vec2 SceneNaraku::WorldToObliqueCanvas(const Vec2& canvasPos, const Vec2& canvasSize, const Vec2& worldPos, float depthOffset) const
{
    // 斜め見下ろし用にワールド座標を45度回したX成分へ変換します。
    float projectedX = worldPos.x - worldPos.y;

    // 斜め見下ろし用に奥行きを圧縮したY成分へ変換します。
    float projectedY = (worldPos.x + worldPos.y) * 0.45f;

    // 深度が大きいほど画面下へずらし、潜っている感覚を足します。
    projectedY += depthOffset * 0.35f;

    // 投影後のXをキャンバス幅に収まるよう0-1へ正規化します。
    float nx = (projectedX / (m_worldHalfSize * 2.0f) + 1.0f) * 0.5f;

    // 投影後のYをキャンバス高さに収まるよう0-1へ正規化します。
    float ny = (projectedY / (m_worldHalfSize * 1.35f) + 1.0f) * 0.5f;

    // 正規化座標をキャンバス上のスクリーン座標へ変換します。
    return { canvasPos.x + nx * canvasSize.x, canvasPos.y + ny * canvasSize.y };
}

// Mini マップを描画する。
void SceneNaraku::DrawMiniMap()
{
    if (m_debugPlayerParams.showMinimap < 0.5f) return;

    // posXを用意する。
    // posX は 位置 X座標を保持し、ImVec2 に渡すときに使う。
    float posX = m_debugPlayerParams.minimapPosX;
    // posY は 位置 Y座標を保持し、ImVec2 に渡すときに使う。
    float posY = m_debugPlayerParams.minimapPosY;
    // size は サイズを保持し、ImVec2 に渡すときに使う。
    float size = m_debugPlayerParams.minimapSize;

    // Next ウィンドウ Posを設定する。
    ImGui::SetNextWindowPos(ImVec2(posX, posY), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(size, size), ImGuiCond_Always);

    // Beginを処理する。
    ImGui::Begin("MiniMap#MiniMapWindow", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoSavedSettings);

    // canvasPosを用意する。
    // canvasPos は canvas 位置を保持し、ImVec2 に渡すときに使う。
    Vec2 canvasPos = { ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y };
    // canvasSize は canvas サイズを保持し、ImVec2 に渡すときに使う。
    Vec2 canvasSize = { size, size };
    // draw は GetWindowDrawList から取得した draw。後続の計算や参照に使う。
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Rect_Filledを加える。
    draw->AddRectFilled(ImVec2(canvasPos.x, canvasPos.y), ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), IM_COL32(20, 24, 24, 180));
    draw->AddRect(ImVec2(canvasPos.x, canvasPos.y), ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), IM_COL32(100, 120, 110, 255), 0.0f, 0, 1.5f);

    // retを用意する。
    // ret は WorldToCanvas から取得した ret。ImVec2 に渡すときに使う。
    Vec2 ret = WorldToCanvas(canvasPos, canvasSize, m_returnPoint, m_mapZoom, m_player.pos);
    draw->AddCircleFilled(ImVec2(ret.x, ret.y), 6.0f, IM_COL32(80, 180, 255, 255));

    // ロープ Pointsの要素数分を順に処理する。各回で 線を加える。
    for (const RopePoint& rope : m_ropePoints)
    {
        // top は WorldToCanvas から取得した top。ImVec2 に渡すときに使う。
        const Vec2 top = WorldToCanvas(canvasPos, canvasSize, rope.topPos, m_mapZoom, m_player.pos);
        // bottom は WorldToCanvas から取得した bottom。ImVec2 に渡すときに使う。
        const Vec2 bottom = WorldToCanvas(canvasPos, canvasSize, rope.bottomPos, m_mapZoom, m_player.pos);
        draw->AddLine(ImVec2(top.x, top.y), ImVec2(bottom.x, bottom.y), IM_COL32(170, 120, 70, 255), 3.0f);
    }

    // 採掘 Pointsの要素数分を順に処理する。各回で Circle_Filledを加える。
    for (const MiningPoint& point : m_miningPoints)
    {
        // visible は 表示のフラグ。条件分岐の切り替えに使う。
        const bool visible = point.mined || point.discovered || point.sensed;

        if (!visible) continue;

        // pを用意する。
        // p は WorldToCanvas から取得した p。ImVec2 に渡すときに使う。
        Vec2 p = WorldToCanvas(canvasPos, canvasSize, point.pos, m_mapZoom, m_player.pos);
        // color は 色を保持し、AddCircleFilled に渡すときに使う。
        ImU32 color = point.mined ? IM_COL32(70, 70, 70, 255) : IM_COL32(185, 155, 90, 255);
        draw->AddCircleFilled(ImVec2(p.x, p.y), 4.0f, color);
    }

    // m_groundRelicsの要素数分を順に処理する。各回で Rect_Filledを加える。
    for (const GroundRelic& relic : m_groundRelics)
    {
        if (!relic.active) continue;
        // p は WorldToCanvas から取得した p。ImVec2 に渡すときに使う。
        Vec2 p = WorldToCanvas(canvasPos, canvasSize, relic.pos, m_mapZoom, m_player.pos);
        draw->AddRectFilled(ImVec2(p.x - 2.0f, p.y - 2.0f), ImVec2(p.x + 2.0f, p.y + 2.0f), IM_COL32(240, 220, 130, 255));
    }

    // m_pinsの要素数分を順に処理する。各回で Circle_Filledを加える。
    for (const Vec2& pin : m_pins)
    {
        // p は WorldToCanvas から取得した p。ImVec2 に渡すときに使う。
        Vec2 p = WorldToCanvas(canvasPos, canvasSize, pin, m_mapZoom, m_player.pos);
        draw->AddCircleFilled(ImVec2(p.x, p.y), 3.0f, IM_COL32(230, 80, 90, 255));
    }

    // 敵一覧の要素数分を順に処理する。各回で Circle_Filledを加える。色を更新する。
    for (const EnemyState& enemy : m_enemies)
    {
        if (!enemy.alive) continue;
        if (enemy.type == EnemyType::Territory)
        {
            // center は WorldToCanvas から取得した 中心。ImVec2 に渡すときに使う。
            const Vec2 center = WorldToCanvas(canvasPos, canvasSize, enemy.territoryCenter, m_mapZoom, m_player.pos);
            // edge は WorldToCanvas から取得した edge。fabs に渡すときに使う。
            const Vec2 edge = WorldToCanvas(canvasPos, canvasSize,
                Add(enemy.territoryCenter, { enemy.territoryRadius, 0.0f }), m_mapZoom, m_player.pos);
            draw->AddCircleFilled(ImVec2(center.x, center.y), std::fabs(edge.x - center.x), IM_COL32(20, 15, 28, 80));
        }

        // p は WorldToCanvas から取得した p。ImVec2 に渡すときに使う。
        Vec2 p = WorldToCanvas(canvasPos, canvasSize, enemy.pos, m_mapZoom, m_player.pos);
        // color は 色を保持し、AddCircleFilled に渡すときに使う。
        ImU32 color = enemy.telegraphTimer > 0.0f ? IM_COL32(255, 200, 60, 255) : IM_COL32(210, 70, 70, 255);

        if (enemy.chargeTimer > 0.0f) color = IM_COL32(255, 80, 40, 255);
        draw->AddCircleFilled(ImVec2(p.x, p.y), 5.0f, color);
    }

    // プレイヤーを用意する。
    // player は WorldToCanvas から取得した プレイヤー。ImVec2 に渡すときに使う。
    Vec2 player = WorldToCanvas(canvasPos, canvasSize, m_player.pos, m_mapZoom, m_player.pos);
    draw->AddCircleFilled(ImVec2(player.x, player.y), 5.0f, IM_COL32(90, 220, 150, 255));

    // 面 Endを用意する。
    // faceEnd は WorldToCanvas から取得した 面 終了。ImVec2 に渡すときに使う。
    Vec2 faceEnd = WorldToCanvas(canvasPos, canvasSize, Add(m_player.pos, Mul(m_player.facing, 3.0f / m_mapZoom)), m_mapZoom, m_player.pos);
    draw->AddLine(ImVec2(player.x, player.y), ImVec2(faceEnd.x, faceEnd.y), IM_COL32(230, 250, 230, 255), 1.5f);

    // Endを処理する。
    ImGui::End();
}

// プレイヤー 位置 デバッグを描画する。
void SceneNaraku::DrawPlayerPositionDebug()
{
    // デバッグウィンドウを表示します。
    ImGui::SetNextWindowPos(ImVec2(20.0f, 400.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 220.0f), ImGuiCond_FirstUseEver);

    // 条件 (ImGui::Begin(u8"プレイヤー位置デバッグ", nullptr, ImGuiWindowFlags_NoNavInputs)) を確認する。
    if (ImGui::Begin(u8"プレイヤー位置デバッグ", nullptr, ImGuiWindowFlags_NoNavInputs))
    {
        // プレイヤーの現在位置と高さを表示
        ImGui::Text(u8"現在位置 X: %.3f, Z: %.3f", m_player.pos.x, m_player.pos.y);
        ImGui::Text(u8"現在高さ Y: %.3f (FeetWorldY: %.3f)",
            GetPlayerAirborneOffset() + GetGroundWorldY(
                m_player.pos, m_player.depth, m_player.floorLayerId),
            m_player.feetWorldY);
        ImGui::Text(u8"現在深度: %.2f", m_player.depth);
        ImGui::Separator();

        // 生成済みマップから小ステージのグリッド座標を計算
        int gridX = -1;
        // gridZ は grid Z座標を保持し、条件を満たすか判定するために使う。
        int gridZ = -1;
        // stageGridSize は ステージ Grid サイズを保持し、条件を満たすか判定するために使う。
        int stageGridSize = 0;

        if (!m_runtimeMap.pieceNames.empty() && !m_runtimeMap.terrainLayers.empty())
        {
            stageGridSize = static_cast<int>(std::sqrt(static_cast<float>(m_runtimeMap.pieceNames.size())));

            if (stageGridSize * stageGridSize == static_cast<int>(m_runtimeMap.pieceNames.size()))
            {
                const NarakuMap::TerrainLayer& firstLayer = m_runtimeMap.terrainLayers.front();
                // stageWidth は ステージ 幅を保持し、条件を満たすか判定するために使う。
                const float stageWidth = static_cast<float>(firstLayer.gridWidth - 1) * firstLayer.cellSize;
                // stageHeight は ステージ 高さを保持し、条件を満たすか判定するために使う。
                const float stageHeight = static_cast<float>(firstLayer.gridHeight - 1) * firstLayer.cellSize;
                // mapHalfWidth は マップ Half 幅を保持し、条件を満たすか判定するために使う。
                const float mapHalfWidth = stageWidth * static_cast<float>(stageGridSize) * 0.5f;
                // mapHalfHeight は マップ Half 高さを保持し、条件を満たすか判定するために使う。
                const float mapHalfHeight = stageHeight * static_cast<float>(stageGridSize) * 0.5f;

                if (stageWidth > 0.0f && m_player.pos.x >= -mapHalfWidth && m_player.pos.x <= mapHalfWidth)
                {
                    gridX = std::min(
                        stageGridSize - 1,
                        static_cast<int>((m_player.pos.x + mapHalfWidth) / stageWidth));
                }

                if (stageHeight > 0.0f && m_player.pos.y >= -mapHalfHeight && m_player.pos.y <= mapHalfHeight)
                {
                    gridZ = std::min(
                        stageGridSize - 1,
                        static_cast<int>((m_player.pos.y + mapHalfHeight) / stageHeight));
                }
            }
        }

        // Textを処理する。
        ImGui::Text(u8"グリッド座標: (%d, %d)", gridX, gridZ);

        // 小ステージ Nameを用意する。
        // pieceName は 小ステージ 名前を保持し、Text に渡すときに使う。
        std::string pieceName = u8"不明";

        if (m_runtimeMap.pieceNames.empty())
        {
            pieceName = u8"未生成(再生成してください)";
        }
        else if (gridX >= 0 && gridX < stageGridSize && gridZ >= 0 && gridZ < stageGridSize)
        {
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            size_t index = static_cast<size_t>(gridZ * stageGridSize + gridX);

            if (index < m_runtimeMap.pieceNames.size())
            {
                pieceName = m_runtimeMap.pieceNames[index];
            }
        }

        ImGui::Text(u8"小ステージ名: %s", pieceName.c_str());
        ImGui::Separator();

        // デバッグの障害調査として、プレイヤーの現在位置のセル属性も表示
        int currentLayerIndex = FindLayerIndexByDepth(m_player.depth);

        if (currentLayerIndex >= 0 && currentLayerIndex < static_cast<int>(m_runtimeMap.terrainLayers.size()))
        {
            const NarakuMap::TerrainLayer& layer = m_runtimeMap.terrainLayers[currentLayerIndex];
            // halfWidth は half 幅を保持し、関連する処理で状態や値を参照するために使う。
            float halfWidth = (layer.gridWidth - 1) * layer.cellSize * 0.5f;
            // halfHeight は half 高さを保持し、関連する処理で状態や値を参照するために使う。
            float halfHeight = (layer.gridHeight - 1) * layer.cellSize * 0.5f;
            // relativeX は relative X座標を保持し、floor に渡すときに使う。
            float relativeX = m_player.pos.x - (layer.center.x - halfWidth);
            // relativeZ は relative Z座標を保持し、floor に渡すときに使う。
            float relativeZ = m_player.pos.y - (layer.center.z - halfHeight);
            // cellX は セル X座標を保持し、条件を満たすか判定するために使う。
            int cellX = static_cast<int>(std::floor(relativeX / layer.cellSize));
            // cellZ は セル Z座標を保持し、条件を満たすか判定するために使う。
            int cellZ = static_cast<int>(std::floor(relativeZ / layer.cellSize));

            // 条件 (cellX >= 0 && cellX < layer.gridWidth - 1 && cellZ >= 0 && cellZ < layer.gridHeig など を確認する。
            if (cellX >= 0 && cellX < layer.gridWidth - 1 && cellZ >= 0 && cellZ < layer.gridHeight - 1)
            {
                // flags は GetCellAttributeFlags から取得した フラグ。後続処理を続けられるか判定するために使う。
                std::uint32_t flags = NarakuMap::GetCellAttributeFlags(layer, cellX, cellZ);
                // attr は attrを保持し、条件を満たすか判定するために使う。
                std::string attr = "";

                if (flags & NarakuMap::CellAttributeBlocked) attr += "Blocked ";
                if (flags & NarakuMap::CellAttributeCliffEdge) attr += "CliffEdge ";
                if (flags & NarakuMap::CellAttributeHazard) attr += "Hazard ";
                if (flags & NarakuMap::CellAttributeRemoved) attr += "Removed ";
                if (attr.empty()) attr = "None (Walkable)";
                ImGui::Text(u8"現在セル(%d, %d) 属性: %s", cellX, cellZ, attr.c_str());
            }
            else
            {
                ImGui::Text(u8"現在セル: レイヤー範囲外 (%d, %d)", cellX, cellZ);
            }
        }
        else
        {
            ImGui::Text(u8"現在レイヤー: 不明 (深度 %.2f)", m_player.depth);
        }
    }

    ImGui::End();
}

// 採掘 進行状況 Barを描画する。
void SceneNaraku::DrawMiningProgressBar()
{
    if (m_miningIndex < 0) return;

    // bar 幅を用意する。
    // barWidth は bar 幅を保持し、ImVec2 に渡すときに使う。
    float barWidth = 260.0f;
    // barHeight は bar 高さを保持し、ImVec2 に渡すときに使う。
    float barHeight = 45.0f;

    // OS画面ではなく、メインウィンドウの作業領域中央を配置基準にします。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // center は 中心を保持し、SetNextWindowPos に渡すときに使う。
    const ImVec2 center(
        viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(barWidth, barHeight), ImGuiCond_Always);

    // フラグを用意する。
    // flags は フラグを保持し、条件を満たすか判定するために使う。
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;

    // 条件 (ImGui::Begin("MiningProgressOverlay##Overlay", nullptr, flags)) を確認する。
    if (ImGui::Begin("MiningProgressOverlay##Overlay", nullptr, flags))
    {
        // text は テキストを保持し、CalcTextSize に渡すときに使う。
        std::string text = u8"採掘中...";
        // textWidth は テキスト 幅を保持し、SetCursorPosX に渡すときに使う。
        float textWidth = ImGui::CalcTextSize(text.c_str()).x;
        ImGui::SetCursorPosX((barWidth - textWidth) * 0.5f);
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), text.c_str());

        // 進行状況を用意する。
        // progress は 進捗を保持し、ProgressBar に渡すときに使う。
        float progress = std::max(0.0f, std::min(1.0f, 1.0f - (m_miningTimer / m_miningDuration)));
        ImGui::ProgressBar(progress, ImVec2(-1.0f, 18.0f), "");
    }

    ImGui::End();
}

// Fishing 進行状況を描画する。
void SceneNaraku::DrawFishingProgress() const
{
    if (m_fishingPhase == FishingPhase::None) return;
    // viewport は GetMainViewport から取得した viewport。SetNextWindowPos に渡すときに使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({ viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.38f }, ImGuiCond_Always, { 0.5f, 0.5f });
    ImGui::SetNextWindowSize({ 330.0f, 62.0f }, ImGuiCond_Always);
    // flags は フラグを保持し、条件を満たすか判定するために使う。
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("FishingProgress##Overlay", nullptr, flags))
    {
        if (m_fishingPhase == FishingPhase::Waiting) ImGui::TextUnformatted(u8"魚の反応を待っています…（Escで中断）");
        else if (m_fishingPhase == FishingPhase::Bite)
        {
            ImGui::TextColored({ 1.0f, 0.8f, 0.15f, 1.0f }, u8"反応あり！ Fキー！");
            // window は ウィンドウを保持し、ProgressBar に渡すときに使う。
            const float window = m_fishingPointIndex >= 0 && m_fishingPoints[static_cast<size_t>(m_fishingPointIndex)].lake ? 1.25f : 1.0f;
            ImGui::ProgressBar(std::max(0.0f, m_fishingTimer / window), { -1.0f, 16.0f });
        }
        else ImGui::TextUnformatted(u8"引き上げ中…");
    }

    ImGui::End();
}

// 中心 Notificationを描画する。
void SceneNaraku::DrawCenterNotification()
{
    if (m_centerNotificationTimer <= 0.0f || m_centerNotification.empty()) return;

    // overlay 幅を用意する。
    // overlayWidth は overlay 幅を保持し、ImVec2 に渡すときに使う。
    constexpr float overlayWidth = 420.0f;
    // overlayHeight は overlay 高さを保持し、ImVec2 に渡すときに使う。
    constexpr float overlayHeight = 48.0f;
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // center は 中心を保持し、SetNextWindowPos に渡すときに使う。
    const ImVec2 center(
        viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(overlayWidth, overlayHeight), ImGuiCond_Always);

    // フラグを用意する。
    // flags は フラグを保持し、条件を満たすか判定するために使う。
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs;

    // 条件 (ImGui::Begin("CenterNotification##Overlay", nullptr, flags)) を確認する。
    if (ImGui::Begin("CenterNotification##Overlay", nullptr, flags))
    {
        // textSize は CalcTextSize から取得した テキスト サイズ。後続の計算や参照に使う。
        const ImVec2 textSize = ImGui::CalcTextSize(m_centerNotification.c_str());
        ImGui::SetCursorPos(ImVec2(
            std::max(0.0f, (overlayWidth - textSize.x) * 0.5f),
            std::max(0.0f, (overlayHeight - textSize.y) * 0.5f)));
        ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.22f, 1.0f), "%s", m_centerNotification.c_str());
    }

    ImGui::End();
}

// Mouse Aim Ground 位置を取得する。
SceneNaraku::Vec2 SceneNaraku::GetMouseAimGroundPosition()
{
    // mousePos は GetMousePosition から取得した mouse 位置。後続の計算や参照に使う。
    const POINT mousePos = GetMousePosition();
    // hWnd は GetActiveWindow から取得した hWnd。後続処理を続けられるか判定するために使う。
    HWND hWnd = GetActiveWindow();

    if (!hWnd) hWnd = GetForegroundWindow();
    // clientRect は clientRectを保持し、GetClientRect に渡すときに使う。
    RECT clientRect{};

    if (hWnd) GetClientRect(hWnd, &clientRect);
    const float screenW = static_cast<float>(std::max(1L, clientRect.right - clientRect.left));
    const float screenH = static_cast<float>(std::max(1L, clientRect.bottom - clientRect.top));

    // スクリーン正規化座標（NDC: -1〜1、画面中央が 0）
    const float ndcX = (static_cast<float>(mousePos.x) / screenW - 0.5f) * 2.0f;
    // ndcY は ndc Y座標を保持し、Mul に渡すときに使う。
    const float ndcY = (static_cast<float>(mousePos.y) / screenH - 0.5f) * -2.0f;

    // カメラ基準の向き
    const Vec2 camForward = GetCameraForward();
    // camRight は GetCameraRight から取得した camRight。Mul に渡すときに使う。
    const Vec2 camRight = GetCameraRight();

    // 画面中心（プレイヤー位置）からマウスカーソル方向へのオフセット
    const float aimRange = m_debugPlayerParams.attackRange * 2.5f;
    return Add(m_player.pos, Add(Mul(camRight, ndcX * aimRange), Mul(camForward, ndcY * aimRange)));
}

// Aim_Direction_From_Mouseの状態を進める。
void SceneNaraku::UpdateAimDirectionFromMouse()
{
    // targetGround は GetMouseAimGroundPosition から取得した 対象 Ground。後続処理を続けられるか判定するために使う。
    const Vec2 targetGround = GetMouseAimGroundPosition();
    // toTarget は Sub から取得した to 対象。Normalize に渡すときに使う。
    const Vec2 toTarget = Sub(targetGround, m_player.pos);

    if (Distance(targetGround, m_player.pos) > 0.05f)
    {
        m_player.facing = Normalize(toTarget);
    }
}
