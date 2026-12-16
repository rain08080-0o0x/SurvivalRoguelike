/**
 * @file SceneNaraku.Town.cpp
 * @brief 所持品画面、街施設、拠点、および取引UIを実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"
#include "NarakuRelicCatalog.h"

using namespace SceneNarakuImplementation;

namespace
{
    // kGroundMeals は kGroundMealsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr SceneNaraku::MealDefinition kGroundMeals[] =
    {
        { SceneNaraku::MealId::FillingMeal, u8"まんぷく飯", 100, 0, 1.00f, 0, 0, 0, 0, 0, 0 },
        { SceneNaraku::MealId::SpicyCurry, u8"激辛カレー", 200, 1, 0.30f, .10f, 0, 0, 0, 0, 5 },
        { SceneNaraku::MealId::DeepMushroom, u8"深層キノコの和え物", 300, 2, .30f, 0, .10f, 0, 0, 0, 5 },
        { SceneNaraku::MealId::MountainSalad, u8"山菜サラダ", 400, 2, .25f, 0, 0, .20f, .20f, 0, 4 },
        { SceneNaraku::MealId::ChefChoice, u8"おまかせセット", 500, 3, .20f, .08f, .08f, 0, 0, 0, 3 },
    };
    // kSecondMeals は kSecondMealsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr SceneNaraku::MealDefinition kSecondMeals[] =
    {
        { SceneNaraku::MealId::FreshFish, u8"フレッシュフィッシュ", 100, 1, .30f, .10f, .10f, 0, 0, 0, 4 },
        { SceneNaraku::MealId::BaseSalad, u8"サラダ", 200, 2, .30f, 0, 0, .30f, 0, 0, 4 },
        { SceneNaraku::MealId::HeartySet, u8"がっつり定食", 300, 3, .30f, .25f, .25f, .25f, 0, 0, 3 },
    };
    // kForwardMeals は kForwardMealsの固定値。対応する処理の既定値や計算の基準にする。
    constexpr SceneNaraku::MealDefinition kForwardMeals[] =
    {
        { SceneNaraku::MealId::FieldPaste, u8"行動食とペースト食", 100, 3, .50f, .50f, .50f, .50f, 0, .50f, 3 },
    };
}

// Use_Mealの条件を満たす場合に処理する。
bool SceneNaraku::TryUseMeal(const MealDefinition& meal)
{
    if (m_money < meal.price)
    {
        ShowCenterNotification(u8"所持金が足りません。");
        return false;
    }

    m_money -= meal.price;
    m_player.hp = std::min(GetMaxHp(), m_player.hp + GetMaxHp() * meal.recoveryRatio);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + GetMaxMental() * meal.recoveryRatio);
    m_fullness = std::min(kFullnessMaximum, m_fullness + kFullnessMaximum * meal.recoveryRatio);
    m_hydration = std::min(kHydrationMaximum, m_hydration + kHydrationMaximum * meal.recoveryRatio);
    m_activeMeal = meal.durationDays > 0 ? meal.id : MealId::None;
    m_mealBuffRemainingSeconds = static_cast<float>(meal.durationDays * 30 * 60);
    SaveProgress();
    ShowCenterNotification(std::string(meal.name) + u8"を食べました。");
    return true;
}

// Meal_Buffの状態を進める。
void SceneNaraku::UpdateMealBuff(float realSeconds)
{
    if (m_activeMeal == MealId::None || m_mealBuffRemainingSeconds <= 0.0f) return;
    m_mealBuffRemainingSeconds = std::max(0.0f, m_mealBuffRemainingSeconds - std::max(0.0f, realSeconds));

    if (m_mealBuffRemainingSeconds <= 0.0f) m_activeMeal = MealId::None;
}

// 所持品を描画する。
void SceneNaraku::DrawInventory()
{
    // 所持品ウィンドウの初期位置を指定します。
    ImGui::SetNextWindowPos(ImVec2(160.0f, 80.0f), ImGuiCond_FirstUseEver);

    // 所持品ウィンドウの初期サイズを指定します。
    ImGui::SetNextWindowSize(ImVec2(620.0f, 700.0f), ImGuiCond_FirstUseEver);

    // 所持品ウィンドウを開始します。
    NarakuUi::Begin(u8"所持品", nullptr, ImGuiWindowFlags_NoCollapse);

    // 条件 (ImGui::Button(u8"← [LB] 地図", ImVec2(140.0f, 28.0f))) を確認する。
    if (ImGui::Button(u8"← [LB] 地図", ImVec2(140.0f, 28.0f))) { m_activeMenuTab = MenuTab::Map; m_inventoryMapShowingMap = true; }
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(0.3f, 0.9f, 1.0f, 1.0f), u8"【 所持品 】");
    ImGui::SameLine();

    if (ImGui::Button(u8"設定 [RB] →", ImVec2(140.0f, 28.0f))) { m_activeMenuTab = MenuTab::Settings; m_inputSettings.OnOpen(); }
    ImGui::SameLine();
    ImGui::TextDisabled(u8" (LB/RB 切替, [B/Esc] 閉じる)");

    // 現在 Weightを用意する。
    // currentWeight は GetCurrentWeight から取得した 現在 Weight。Text に渡すときに使う。
    const float currentWeight = GetCurrentWeight();
    // maxWeight は GetMaxWeight から取得した 最大 Weight。Text に渡すときに使う。
    const float maxWeight = GetMaxWeight();
    ImGui::Text(u8"重量: %.0f / %.0f  %.0f%%", currentWeight, maxWeight, currentWeight / maxWeight * 100.0f);
    ImGui::Separator();

    // 所持旧器を一覧表示します。
    for (int i = 0; i < static_cast<int>(m_inventory.size()); ++i)
    {
        ImGui::PushID(i);

        // 表示対象の旧器を取得します。
        const RelicItem& item = m_inventory[i];

        // Selectableに渡す表示文字列を作ります。
        char label[128];

        // 未鑑定中は重量だけを見せ、売値は帰還鑑定まで伏せます。
        const std::size_t typeIndex = static_cast<std::size_t>(item.type);
        // identified は identifiedのフラグ。条件分岐の切り替えに使う。
        const bool identified = typeIndex < m_identifiedRelics.size() && m_identifiedRelics[typeIndex];

        if (identified)
        {
            if (item.type == RelicType::Offensive)
                std::snprintf(label, sizeof(label), u8"%s%s  重量 %.0f  使用 %d/%d", GetRelicDisplayName(item), item.broken ? u8"（破損）" : "", item.weight, item.remainingUses, item.maxUses);
            else
                std::snprintf(label, sizeof(label), u8"%s%s  重量 %.0f  売値 %d", GetRelicDisplayName(item), item.broken ? u8"（破損）" : "", item.weight, item.value);
        }
        else
        {
            std::snprintf(label, sizeof(label), u8"%s  重量 %.0f  売値 ?", GetRelicDisplayName(item), item.weight);
        }

        // クリックされた旧器を選択状態にします。
        if (ImGui::Selectable(label, m_selectedInventory == i)) m_selectedInventory = i;

        // IDを取り出す。
        ImGui::PopID();
    }

    // 有効な旧器が選ばれている時だけ捨てるボタンを出します。
    if (m_selectedInventory >= 0 && m_selectedInventory < static_cast<int>(m_inventory.size()))
    {
        RelicItem& selected = m_inventory[m_selectedInventory];

        if (selected.type == RelicType::MentalRecovery && !selected.broken && ImGui::Button(u8"精神力を回復する"))
        {
            UseMentalRecoveryRelic(m_selectedInventory);
            m_selectedInventory = -1;
            ImGui::End();
            return;
        }
        else if (selected.type == RelicType::Survival)
        {
            if (ImGui::Checkbox(u8"致死時に自動発動", &selected.autoTrigger)) SaveProgress();
        }

        if (selected.type == RelicType::Unique)
            ImGui::TextWrapped(u8"不思議な力が込められている気がする");
        // 選択旧器を現在位置に捨てます。
        if (ImGui::Button(u8"選択した旧器を捨てる"))
        {
            // 所持品から地面旧器へ移します。
            DropInventoryItem(m_selectedInventory);

            // 削除後の添字ズレを避けるため選択を解除します。
            m_selectedInventory = -1;
        }
    }

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::Text(u8"食料: %d（重量 %d）", m_foodCount, m_foodCount);

    if (m_overlayReturnMode != Mode::Surface && m_foodCount > 0 &&
        (m_player.hp < GetMaxHp() || m_fullness < kFullnessMaximum || m_hydration < kHydrationMaximum) &&
        ImGui::Button(u8"食料を使う（HP+20 / 満腹度+10 / 水分+75）"))
    {
        UseFood();

        if (m_foodUseTimer > 0.0f) m_mode = m_overlayReturnMode;
    }

    ImGui::Text(u8"加熱食料: %d（重量 %d）", m_heatedFoodCount, m_heatedFoodCount);

    if (m_overlayReturnMode != Mode::Surface && m_heatedFoodCount > 0 &&
        ImGui::Button(u8"加熱食料を使う（HP+40 / 満腹度+25 / 水分+75 / 精神力+5）"))
    {
        UseHeatedFood();

        if (m_foodUseTimer > 0.0f) m_mode = m_overlayReturnMode;
    }

    if (m_foodCount > 0 && !m_cookingKits.empty() && ImGui::Button(u8"食料を加熱する（60秒 / 料理セット1回）"))
    {
        StartCooking(CookingTarget::HeatFood);
        ImGui::End();
        return;
    }

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::Text(u8"行動食1号: %d（重量 %.0f）", m_rationOneCount, m_rationOneCount * kRationOneWeight);

    if (m_overlayReturnMode != Mode::Surface && m_rationOneCount > 0 &&
        ImGui::Button(u8"行動食1号を使う（満腹度最大 / 5分間減少無効）"))
    {
        UseRationOne();
    }

    if (m_rationFullnessWardTimer > 0.0f)
        ImGui::TextDisabled(u8"満腹度減少無効: %.1f秒", m_rationFullnessWardTimer);
    if (m_rationHydrationPenaltyTimer > 0.0f)
        ImGui::TextDisabled(u8"水分消費1.25倍: %.1f秒", m_rationHydrationPenaltyTimer);

    // Textを処理する。
    ImGui::Text(u8"見たことない魚: 生 %d / 調理済み %d（重量 各%.0f）",
        m_rawFishCount, m_cookedFishCount, kUnknownFishWeight);
    if (m_overlayReturnMode != Mode::Surface && m_rawFishCount > 0 &&
        ImGui::Button(u8"魚を生で食べる（満腹度+10 / 精神力+5）")) UseRawFish();
    if (m_overlayReturnMode != Mode::Surface && m_cookedFishCount > 0 &&
        ImGui::Button(u8"調理済みの魚を食べる（満腹度+50 / 精神力+25）")) UseCookedFish();
    if (m_overlayReturnMode != Mode::Surface && m_rawFishCount > 0 && !m_cookingKits.empty() &&
        ImGui::Button(u8"魚を調理する（60秒 / 料理セット1回）"))
    {
        StartCooking(CookingTarget::CookFish);
        ImGui::End();
        return;
    }

    // fishNames は fishNamesを保持し、Text に渡すときに使う。
    static const char* fishNames[] = { u8"魚（小）", u8"魚（中）", u8"魚（大）" };

    // sizeが3未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
    for (int size = 0; size < 3; ++size)
    {
        ImGui::PushID(3000 + size);
        ImGui::Text(u8"%s: 生 %d / 調理済み %d（重量 %.0f）", fishNames[size],
            m_rawSizedFish[static_cast<size_t>(size)], m_cookedSizedFish[static_cast<size_t>(size)], kSizedFishWeights[static_cast<size_t>(size)]);
        if (m_overlayReturnMode != Mode::Surface && m_rawSizedFish[static_cast<size_t>(size)] > 0 && ImGui::SmallButton(u8"生で食べる"))
            UseSizedFish(static_cast<FishSize>(size), false);
        ImGui::SameLine();

        if (m_overlayReturnMode != Mode::Surface && m_cookedSizedFish[static_cast<size_t>(size)] > 0 && ImGui::SmallButton(u8"調理済みを食べる"))
            UseSizedFish(static_cast<FishSize>(size), true);
        ImGui::SameLine();

        if (m_overlayReturnMode != Mode::Surface && m_rawSizedFish[static_cast<size_t>(size)] > 0 && !m_cookingKits.empty() && ImGui::SmallButton(u8"調理する"))
        {
            m_cookingFishSize = size;
            StartCooking(CookingTarget::CookSizedFish);
            ImGui::PopID(); ImGui::End(); return;
        }

        ImGui::PopID();
    }

    ImGui::Text(u8"カートリッジ: %d（重量 %.0f）", m_cartridgeCount,
        m_cartridgeCount * kCartridgeWeight);

    // Separatorを処理する。
    ImGui::Separator();
    ImGui::Text(u8"水分: %.1f / 100", m_hydration);

    // iがstatic_cast<int>(m_waterBottles.size())未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
    for (int i = 0; i < static_cast<int>(m_waterBottles.size()); ++i)
    {
        WaterBottle& bottle = m_waterBottles[static_cast<std::size_t>(i)];
        ImGui::PushID(1000 + i);
        ImGui::Text(u8"水筒%d: %.0f/100（%s）", i + 1, bottle.amount, GetWaterQualityName(bottle.quality));

        if (bottle.amount > 0.0f && m_hydration < kHydrationMaximum && ImGui::SmallButton(u8"25飲む"))
            DrinkFromBottle(i);
        if (bottle.amount > 0.0f)
        {
            ImGui::SameLine();

            if (ImGui::SmallButton(u8"全量捨てる")) DiscardBottleWater(i);
        }

        if (bottle.amount > 0.0f && bottle.quality == WaterQuality::Unboiled && !m_cookingKits.empty())
        {
            ImGui::SameLine();

            if (ImGui::SmallButton(u8"煮沸する"))
            {
                StartCooking(CookingTarget::BoilBottle, i);
                ImGui::PopID();
                ImGui::End();
                return;
            }
        }

        ImGui::PopID();
    }

    ImGui::Text(u8"料理セット: %d個", static_cast<int>(m_cookingKits.size()));

    // iがstatic_cast<int>(m_cookingKits.size())未満の範囲を順に処理する。各回で TextDisabledを処理する。
    for (int i = 0; i < static_cast<int>(m_cookingKits.size()); ++i)
        ImGui::TextDisabled(u8"  %d: 残り%d/5回", i + 1, m_cookingKits[static_cast<std::size_t>(i)].remainingUses);

    // Separatorを処理する。
    ImGui::Separator();
    auto& accessibleLights = GetAccessibleLights();

    if (m_webTerrainTrial)
        ImGui::Text(m_webCampaign ? u8"ライト: 使用時間無制限 / %s" : u8"試作用ライト: 使用時間無制限 / %s",
            m_portableLightOn ? u8"点灯中" : u8"消灯中");
    else
        ImGui::Text(u8"ライト: %d個 / %s", static_cast<int>(accessibleLights.size()),
            m_portableLightOn ? u8"点灯中" : u8"消灯中");
    ImGui::BeginDisabled(!m_portableLightOn && !IsPortableLightAvailable());

    if (ImGui::Button(m_portableLightOn ? u8"ライトを消灯" : u8"ライトを点灯")) TogglePortableLight();
    ImGui::EndDisabled();

    // iがstatic_cast<int>(accessibleLights.size())未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
    for (int i = 0; i < static_cast<int>(accessibleLights.size()); ++i)
    {
        PortableLight& light = accessibleLights[static_cast<std::size_t>(i)];
        ImGui::PushID(5000 + i);

        if (light.broken)
            ImGui::Text(u8"ライト%d（破損 / 重量5 / 売値5G）", i + 1);
        else
            ImGui::Text(u8"ライト%d（残り %.0f:%02.0f / 重量5）", i + 1,
                std::floor(light.remainingSeconds / 60.0f), std::fmod(light.remainingSeconds, 60.0f));
        ImGui::SameLine();

        if (ImGui::SmallButton(u8"捨てる"))
        {
            accessibleLights.erase(accessibleLights.begin() + i);

            if (!IsPortableLightAvailable()) m_portableLightOn = false;
            if (m_overlayReturnMode == Mode::Surface) SaveProgress();
            ImGui::PopID();
            break;
        }

        ImGui::PopID();
    }

    if (ImGui::Button(u8"探窟を放棄して自宅へ戻る")) m_mode = Mode::AbandonConfirm;

    // 所持品ウィンドウを閉じます。
    ImGui::End();
}
// 採掘地点に残っている出力を解除し、取得品を探索中の所持品へ入れる。
void SceneNaraku::PickUpPendingRelic()
{
    // 発見中の旧器を所持品へ追加します。
    m_inventory.push_back(m_pendingRelic);

    if (m_pendingRelicMiningIndex >= 0 &&
        m_pendingRelicMiningIndex < static_cast<int>(m_miningPoints.size()))
    {
        m_miningPoints[static_cast<std::size_t>(m_pendingRelicMiningIndex)].outputPending = false;
    }

    m_pendingRelicMiningIndex = -1;

    // 探索モードへ戻ります。
    m_mode = Mode::Explore;

    // HUDログに取得を出します。
    AddMessage(u8"旧器を拾いました。");
    SaveProgress();
}

// 採掘した旧器を拾うか、その場に置くか選択する。
void SceneNaraku::DrawRelicPrompt()
{
    // メインウィンドウの作業領域中央へ、確認ウィンドウ自身の中央を合わせます。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // center は 中心を保持し、SetNextWindowPos に渡すときに使う。
    const ImVec2 center(
        viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    // 旧器確認ウィンドウのサイズを固定します。
    ImGui::SetNextWindowSize(ImVec2(420.0f, 180.0f), ImGuiCond_Always);

    // 旧器確認ウィンドウを開始します。
    NarakuUi::Begin(u8"旧器を発見", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

    // 発見した旧器名を表示します。
    ImGui::Text(u8"%s を発見", GetRelicDisplayName(m_pendingRelic));

    // 発見した旧器の重量を表示します。
    ImGui::Text(u8"重量: %.0f", m_pendingRelic.weight);
    ImGui::Text(u8"活性度: +%d（拾得後 %d）", GetRelicActivity(m_pendingRelic), GetCurrentActivity() + GetRelicActivity(m_pendingRelic));

    // 拾った後の総重量を表示します。
    ImGui::Text(u8"拾得後重量: %.0f / %.0f", GetCurrentWeight() + m_pendingRelic.weight, GetPickupWeightLimit());

    // 150%上限を超えない場合だけ拾うボタンを出します。
    if (GetCurrentWeight() + m_pendingRelic.weight <= GetPickupWeightLimit())
    {
        // 旧器を所持品に入れます。
        if (ImGui::Button(u8"拾う")) PickUpPendingRelic();

        // Leaveボタンを横並びにします。
        ImGui::SameLine();
    }

    // 150%上限を超える場合は拾えない理由を表示します。
    else
    {
        // 重量上限超過メッセージを表示します。
        ImGui::Text(u8"これ以上は重すぎて拾えません。");
    }

    // 旧器を拾わず地面に置いたままにします。
    if (NarakuUi::BackButton(u8"置いていく"))
    {
        // 発見中の旧器を地面旧器として再登録します。
        m_groundRelics.push_back({ m_pendingRelic, m_pendingRelicPos, m_pendingRelicDepth, true,
            m_pendingRelicMiningIndex });
        m_pendingRelicMiningIndex = -1;

        // 探索モードへ戻ります。
        m_mode = Mode::Explore;

        // HUDログに放置を出します。
        AddMessage(u8"旧器をその場に置きました。");
        SaveProgress();
    }

    // 旧器確認ウィンドウを閉じます。
    ImGui::End();
}

// 帰還 Confirmを描画する。
void SceneNaraku::DrawReturnConfirm()
{
    ImGui::SetNextWindowPos(ImVec2(460.0f, 230.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(400.0f, 170.0f), ImGuiCond_Always);
    NarakuUi::Begin(u8"帰還確認", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextWrapped(u8"現在の持ち物を持って帰還します。帰還後、未鑑定の遺物は自動で鑑定されます。");

    if (ImGui::Button(u8"帰還する", ImVec2(130.0f, 0.0f))) FinishReturn();
    ImGui::SameLine();

    if (NarakuUi::BackButton(u8"探索を続ける", ImVec2(130.0f, 0.0f))) m_mode = Mode::Explore;
    ImGui::End();
}

// 水場 Promptを描画する。
void SceneNaraku::DrawWaterPrompt()
{
    // viewport は GetMainViewport から取得した viewport。後続の計算や参照に使う。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    // center は 中心を保持し、SetNextWindowPos に渡すときに使う。
    const ImVec2 center(
        viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(430.0f, 190.0f), ImGuiCond_Always);
    NarakuUi::Begin(u8"水場", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    // waterType は waterTypeを保持し、Text に渡すときに使う。
    const char* waterType = (m_pendingWaterFlags & NarakuMap::CellAttributeWaterLake) != 0u
        ? u8"湖" : ((m_pendingWaterFlags & NarakuMap::CellAttributeWaterPond) != 0u ? u8"池" : u8"溜り");
    ImGui::Text(u8"水場区分: %s", waterType);
    ImGui::Text(u8"現在の水分: %.1f / 100", m_hydration);
    ImGui::TextDisabled(u8"奈落の水は未煮沸です。直接飲むと食中毒の可能性があります。");

    // 条件 (m_hydration < kHydrationMaximum && ImGui::Button(u8"直接飲む（水分+25）", ImVec2(190.0f,  など を確認する。
    if (m_hydration < kHydrationMaximum && ImGui::Button(u8"直接飲む（水分+25）", ImVec2(190.0f, 0.0f)))
    {
        DrinkWater(kWaterDrinkAmount, WaterQuality::Unboiled, GetWaterFoodPoisoningChance());
        m_mode = Mode::Explore;
    }

    // emptyBottleを用意する。
    // emptyBottle は find_if から取得した emptyBottle。後続処理を続けられるか判定するために使う。
    const auto emptyBottle = std::find_if(m_waterBottles.begin(), m_waterBottles.end(),
        [](const WaterBottle& bottle) { return bottle.amount <= 0.0f; });
    if (emptyBottle != m_waterBottles.end() && ImGui::Button(u8"空の水筒へ汲む（100）", ImVec2(190.0f, 0.0f)))
    {
        emptyBottle->amount = kWaterBottleCapacity;
        emptyBottle->quality = WaterQuality::Unboiled;
        emptyBottle->foodPoisoningChance = GetWaterFoodPoisoningChance();
        AddMessage(u8"空の水筒へ未煮沸の水を汲みました。");
        m_mode = Mode::Explore;
    }

    if (emptyBottle == m_waterBottles.end()) ImGui::TextDisabled(u8"空の水筒がありません。");

    // 条件 (NarakuUi::BackButton(u8"戻る")) を確認する。
    if (NarakuUi::BackButton(u8"戻る")) m_mode = Mode::Explore;
    ImGui::End();
}

// Abandon_Confirmを描画する。
void SceneNaraku::DrawAbandonConfirm()
{
    ImGui::SetNextWindowPos(ImVec2(440.0f, 220.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(440.0f, 190.0f), ImGuiCond_Always);
    NarakuUi::Begin(u8"探窟放棄の確認", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::TextWrapped(m_webCampaign ? u8"今回の荷物と帰還報酬を失い、地上へ戻ります。" :
        m_webTerrainTrial ? u8"Web地形試作を終了してタイトルへ戻ります。" :
        u8"今回持ち込んだ物と取得物、帰還報酬を失い、レベル進行が0.5戻ります。満腹度と水分は維持されます。");
    if (ImGui::Button(u8"放棄する", ImVec2(130.0f, 0.0f))) AbandonDive();
    ImGui::SameLine();

    if (NarakuUi::BackButton(u8"戻る", ImVec2(130.0f, 0.0f))) m_mode = Mode::Inventory;
    ImGui::End();
}

// 現在 状態を描画する。
void SceneNaraku::DrawCurrentStatus()
{
    if (!ImGui::CollapsingHeader(u8"現在のステータス", ImGuiTreeNodeFlags_DefaultOpen)) return;

    // equipmentを用意する。
    // equipment は GetEquipmentBonus から取得した equipment。Text に渡すときに使う。
    const EquipmentBonus equipment = GetEquipmentBonus();
    ImGui::Text(u8"装備  頭:%s / 胴:%s / 武器:%s", GetArmorName(m_equippedHeadArmor),
        GetArmorName(m_equippedBodyArmor), GetWeaponName(m_equippedWeapon));
    if (m_webTerrainTrial)
        ImGui::Text(u8"HP %.0f / %.0f  防具の深度軽減 %.0f%%",
            m_player.hp, GetMaxHp(), GetWebTerrainProtection() * 100.0f);
    else ImGui::Text(u8"Lv%d  HP %.0f / %.0f", m_level, m_player.hp, GetMaxHp());
    ImGui::Text(u8"スタミナ %.0f / %.0f  精神力 %.0f / %.0f", m_player.stamina, GetMaxStamina(), m_player.mental, GetMaxMental());
    ImGui::Text(u8"満腹度 %.0f / 100  水分 %.0f / 100  重量 %.0f / %.0f", m_fullness, m_hydration, GetCurrentWeight(), GetMaxWeight());
    ImGui::Text(u8"攻撃力 %.2f  防御倍率 %.0f%%", GetAttackPower(), GetDefenseMultiplier() * 100.0f);
    ImGui::Text(u8"歩行 %.2fm/s  走行 %.2fm/s", GetMoveSpeed(), GetRunSpeed());
    ImGui::Text(u8"スタミナ回復 %.2f/s  精神遺物回復 %.2f", m_debugPlayerParams.staminaRecoverPerSecond * GetStaminaRecoveryMultiplier(),
        10.0f * GetMentalRecoveryMultiplier());
    ImGui::Text(u8"採掘速度 %.0f%%  ロープ上昇 %.2f / 降下 %.2f",
        GetMiningSpeedMultiplier() * 100.0f, GetRopeSpeed(true), GetRopeSpeed(false));
    ImGui::Text(u8"装備HP回復 %.2f/s", equipment.hpRecoveryPerSecond);
}

// 地上施設 Navigationを描画する。
void SceneNaraku::DrawTownNavigation()
{
    ImGui::Separator();
    ImGui::TextUnformatted(u8"地上施設");
    // drawDestination は draw 移動先を保持し、関連する処理で状態や値を参照するために使う。
    const auto drawDestination = [this](const char* label, Mode destination)
    {
        // locked は lockedのフラグ。条件分岐の切り替えに使う。
        const bool locked = destination == Mode::QuestDesk && !IsQuestDeskUnlocked();
        ImGui::BeginDisabled(m_mode == destination || locked);

        if (ImGui::Button(label, ImVec2(120.0f, 0.0f))) m_mode = destination;
        ImGui::EndDisabled();

        if (locked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip(u8"第一層上層へ入ると解放されます。");
    };
    drawDestination(u8"自宅", Mode::Home);
    ImGui::SameLine();
    drawDestination(u8"商店", Mode::GeneralShop);
    ImGui::SameLine();
    drawDestination(u8"武具屋", Mode::Armory);
    ImGui::SameLine();
    drawDestination(u8"レストラン", Mode::Restaurant);
    ImGui::SameLine();
    drawDestination(u8"依頼受付", Mode::QuestDesk);
}

// 地上施設 フレームを描画する。
void SceneNaraku::DrawTownFrame(
    const char* title,
    const std::function<void()>& drawCenterContent,
    Mode returnMode,
    const char* returnLabel)
{
    // ###TownMainWindow を指定することで、タイトルバーの施設名は切り替えつつ、
    // ImGui内部のウィンドウIDを共通化して場所切り替え時の位置・サイズ変動を防止する
    char windowTitleWithId[256];
    std::snprintf(windowTitleWithId, sizeof(windowTitleWithId), "%s###TownMainWindow",
        (title != nullptr && title[0] != '\0') ? title : u8"拠点");

    // Next ウィンドウ Posを設定する。
    ImGui::SetNextWindowPos(ImVec2(100.0f, 40.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1180.0f, 760.0f), ImGuiCond_FirstUseEver);

    if (!NarakuUi::Begin(windowTitleWithId, nullptr, ImGuiWindowFlags_NoCollapse))
    {
        ImGui::End();
        return;
    }

    // web 地表 商店を用意する。
    // webSurfaceShop は webSurfaceShopのフラグ。条件分岐の切り替えに使う。
    const bool webSurfaceShop = m_webCampaign || (m_webTerrainTrial && returnMode == Mode::Surface);

    if (NarakuUi::BackButton(webSurfaceShop ? u8"街へ戻る" : returnLabel, ImVec2(140.0f, 0.0f)))
    {
        m_mode = webSurfaceShop ? Mode::Explore : returnMode;
        ImGui::End();
        return;
    }

    if (m_mode == Mode::Restaurant || m_mode == Mode::QuestDesk)
    {
        ImGui::SameLine();
        ImGui::BeginDisabled(m_mode == Mode::Restaurant && !IsQuestDeskUnlocked());

        if (ImGui::Button(m_mode == Mode::Restaurant ? u8"依頼受付タブ" : u8"レストランタブ",
            ImVec2(150.0f, 0.0f)))
            m_mode = m_mode == Mode::Restaurant ? Mode::QuestDesk : Mode::Restaurant;
        ImGui::EndDisabled();

        if (m_mode == Mode::Restaurant && !IsQuestDeskUnlocked() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip(u8"第一層上層へ到達すると解放されます。");
    }

    ImGui::Spacing();

    // 条件 (ImGui::BeginTable("Town3PaneTable", 3, ImGuiTableFlags_BordersInnerV | ImGuiTable など を確認する。
    if (ImGui::BeginTable("Town3PaneTable", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_Resizable))
    {
        ImGui::TableSetupColumn("LeftPane", ImGuiTableColumnFlags_WidthStretch, 0.30f);
        ImGui::TableSetupColumn("CenterPane", ImGuiTableColumnFlags_WidthStretch, 0.40f);
        ImGui::TableSetupColumn("RightPane", ImGuiTableColumnFlags_WidthStretch, 0.30f);

        // TableNextRowを処理する。
        ImGui::TableNextRow();

        // 左ペイン (30%): 装備情報・次回持ち込み品
        ImGui::TableSetColumnIndex(0);
        DrawTownLeftPane();

        // 中央ペイン (40%): 各施設情報
        ImGui::TableSetColumnIndex(1);

        if (drawCenterContent)
        {
            drawCenterContent();
        }

        // 右ペイン (30%): プレイヤーステータス表
        ImGui::TableSetColumnIndex(2);
        DrawTownRightPane();

        // Tableを終える。
        ImGui::EndTable();
    }

    // Endを処理する。
    ImGui::End();

    // 商店 Transaction Modalを描画する。
    DrawShopTransactionModal();
    DrawArmoryPurchaseModal();
}

// 地上施設 Left Paneを描画する。
void SceneNaraku::DrawTownLeftPane()
{
    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【装備情報】");
    ImGui::Separator();
    ImGui::Text(u8"武器: %s", GetWeaponName(m_equippedWeapon));
    ImGui::Text(u8"頭  : %s", GetArmorName(m_equippedHeadArmor));
    ImGui::Text(u8"胴体: %s", GetArmorName(m_equippedBodyArmor));

    if (HasRelicArmorSetEffect())
    {
        ImGui::TextColored(ImVec4(0.75f, 0.55f, 1.0f, 1.0f), u8"※遺物装備セット発動中");
    }

    if (HasUnknownArmorSetEffect())
    {
        ImGui::TextColored(ImVec4(0.35f, 1.0f, 0.65f, 1.0f), u8"※未知の装備セット発動中");
    }

    // Spacingを処理する。
    ImGui::Spacing();
    ImGui::Spacing();

    // TextColoredを処理する。
    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【次回持ち込みアイテム】");
    ImGui::Separator();

    // 条件 (ImGui::BeginChild("TownLoadoutItemsList", ImVec2(0.0f, 320.0f), true)) を確認する。
    if (ImGui::BeginChild("TownLoadoutItemsList", ImVec2(0.0f, 320.0f), true))
    {
        // hasItem は has アイテムのフラグ。条件分岐の切り替えに使う。
        bool hasItem = false;

        if (m_loadoutFoodCount > 0)
        {
            ImGui::BulletText(u8"食料 x %d", m_loadoutFoodCount);
            hasItem = true;
        }

        if (m_loadoutHeatedFoodCount > 0)
        {
            ImGui::BulletText(u8"加熱食料 x %d", m_loadoutHeatedFoodCount);
            hasItem = true;
        }

        if (m_loadoutRationOneCount > 0) { ImGui::BulletText(u8"行動食1号 x %d", m_loadoutRationOneCount); hasItem = true; }
        if (m_loadoutRawFishCount > 0) { ImGui::BulletText(u8"見たことない魚 x %d", m_loadoutRawFishCount); hasItem = true; }
        if (m_loadoutCookedFishCount > 0) { ImGui::BulletText(u8"調理済みの魚 x %d", m_loadoutCookedFishCount); hasItem = true; }
        if (m_loadoutCartridgeCount > 0) { ImGui::BulletText(u8"カートリッジ x %d", m_loadoutCartridgeCount); hasItem = true; }
        // m_storedWaterBottlesの要素数分を順に処理する。各回で BulletTextを処理する。has アイテムを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedWaterBottles.size(); ++i)
        {
            const auto& bottle = m_storedWaterBottles[i];

            if (bottle.selectedForLoadout)
            {
                ImGui::BulletText(u8"水筒%d (水量%.0f, %s)", static_cast<int>(i + 1), bottle.amount, GetWaterQualityName(bottle.quality));
                hasItem = true;
            }
        }

        // m_storedCookingKitsの要素数分を順に処理する。各回で BulletTextを処理する。has アイテムを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedCookingKits.size(); ++i)
        {
            const auto& kit = m_storedCookingKits[i];

            if (kit.selectedForLoadout)
            {
                ImGui::BulletText(u8"料理セット%d (残%d回)", static_cast<int>(i + 1), kit.remainingUses);
                hasItem = true;
            }
        }

        // m_storedPortableLightsの要素数分を順に処理する。各回で BulletTextを処理する。has アイテムを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedPortableLights.size(); ++i)
        {
            const auto& light = m_storedPortableLights[i];

            if (light.selectedForLoadout)
            {
                ImGui::BulletText(u8"ライト%d (%s, 残%.0f秒)", static_cast<int>(i + 1),
                    light.broken ? u8"破損" : u8"使用可", light.remainingSeconds);
                hasItem = true;
            }
        }

        // iがstatic_cast<std::size_t>(RelicType::Count)未満の範囲を順に処理する。各回で BulletTextを処理する。has アイテムを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < static_cast<std::size_t>(RelicType::Count); ++i)
        {
            if (m_loadoutRelics[i] > 0)
            {
                ImGui::BulletText(u8"%s x %d", GetRelicTypeName(static_cast<RelicType>(i)), m_loadoutRelics[i]);
                hasItem = true;
            }
        }

        if (!hasItem)
        {
            ImGui::TextDisabled(u8"（持ち込みアイテムなし）");
        }
    }

    ImGui::EndChild();

    // loadoutWeightを用意する。
    // loadoutWeight は loadoutWeightを保持し、条件を満たすか判定するために使う。
    float loadoutWeight = 10.0f + static_cast<float>(m_loadoutFoodCount + m_loadoutHeatedFoodCount);
    loadoutWeight += static_cast<float>(m_loadoutRationOneCount) * kRationOneWeight;
    loadoutWeight += static_cast<float>(m_loadoutRawFishCount + m_loadoutCookedFishCount) * kUnknownFishWeight;

    // m_loadoutRawSizedFishの要素数分を順に処理する。各回で loadoutWeightを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (size_t i = 0; i < m_loadoutRawSizedFish.size(); ++i)
        loadoutWeight += static_cast<float>(m_loadoutRawSizedFish[i] + m_loadoutCookedSizedFish[i]) * kSizedFishWeights[i];
    loadoutWeight += static_cast<float>(m_loadoutCartridgeCount) * kCartridgeWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedWaterBottles.begin(), m_storedWaterBottles.end(),
        [](const WaterBottle& b) { return b.selectedForLoadout; })) * kWaterBottleWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedCookingKits.begin(), m_storedCookingKits.end(),
        [](const CookingKit& k) { return k.selectedForLoadout; })) * kCookingKitWeight;
    loadoutWeight += static_cast<float>(std::count_if(m_storedPortableLights.begin(), m_storedPortableLights.end(),
        [](const PortableLight& light) { return light.selectedForLoadout; })) * kPortableLightWeight;
    // iがstatic_cast<std::size_t>(RelicType::Count)未満の範囲を順に処理する。各回で loadoutWeightを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < static_cast<std::size_t>(RelicType::Count); ++i)
    {
        loadoutWeight += GetRelicWeight(static_cast<RelicType>(i)) * static_cast<float>(m_loadoutRelics[i]);
    }

    // maxWeight は GetMaxWeight から取得した 最大 Weight。後続処理を続けられるか判定するために使う。
    const float maxWeight = GetMaxWeight();
    ImGui::Spacing();
    ImGui::Text(u8"開始重量: %.0f / %.0f", loadoutWeight, maxWeight);

    if (loadoutWeight > maxWeight)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.30f, 1.0f), u8"※重量制限オーバー");
    }
}

// 地上施設 Right Paneを描画する。
void SceneNaraku::DrawTownRightPane()
{
    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【プレイヤー情報】");
    ImGui::Separator();

    // 条件 (ImGui::BeginTable("PlayerStatusTable", 2, ImGuiTableFlags_Borders | ImGuiTableFla など を確認する。
    if (ImGui::BeginTable("PlayerStatusTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn(u8"項目", ImGuiTableColumnFlags_WidthFixed, 140.0f);
        ImGui::TableSetupColumn(u8"内容", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        // addRowを用意する。
        // addRow は add 行を保持し、関連する処理で状態や値を参照するために使う。
        auto addRow = [](const char* label, const char* value) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(value);
        };

        // bufを用意する。
        // buf は bufを保持し、snprintf に渡すときに使う。
        char buf[128];

        // snprintfを処理する。
        if (m_webTerrainTrial)
        {
            std::snprintf(buf, sizeof(buf), "%.0f%%", GetWebTerrainProtection() * 100.0f);
            addRow(u8"防具の深度軽減", buf);
        }
        else
        {
            std::snprintf(buf, sizeof(buf), "%d", m_level);
            addRow(u8"Lv", buf);
        }

        // addRowを処理する。
        addRow(u8"階級", GetRankName(m_adventurerRank));

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%d G", m_money);
        addRow(u8"所持金", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f (%.0f)", GetMaxHp(), m_player.hp);
        addRow(u8"最大HP(現在HP)", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f", GetMaxStamina());
        addRow(u8"最大スタミナ", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f (%.0f)", GetMaxMental(), m_player.mental);
        addRow(u8"最大精神力(現在精神力)", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f", GetMaxWeight());
        addRow(u8"最大重量", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f", m_fullness);
        addRow(u8"満腹度", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f", m_hydration);
        addRow(u8"水分", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.1f", GetAttackPower());
        addRow(u8"攻撃力", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f%%", GetDefenseMultiplier() * 100.0f);
        addRow(u8"防御力", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.1f /s", m_debugPlayerParams.staminaRecoverPerSecond * GetStaminaRecoveryMultiplier());
        addRow(u8"スタミナ回復速度", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.0f%%", GetMiningSpeedMultiplier() * 100.0f);
        addRow(u8"採掘速度", buf);

        // snprintfを処理する。
        std::snprintf(buf, sizeof(buf), "%.2fm/s : %.2fm/s", GetRopeSpeed(true), GetRopeSpeed(false));
        addRow(u8"ロープ昇降速度", buf);

        // Tableを終える。
        ImGui::EndTable();
    }

    // Spacingを処理する。
    ImGui::Spacing();
    // kWeekdayNames は kWeekdayNamesを保持し、Text に渡すときに使う。
    static const char* kWeekdayNames[] = { u8"月", u8"火", u8"水", u8"木", u8"金", u8"土", u8"日" };
    const int weekSecond = static_cast<int>(std::fmod(std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds));
    // day は dayを保持し、配列や一覧の参照位置を指定する。
    const int day = weekSecond / static_cast<int>(kGameDaySeconds);
    const int daySecond = weekSecond % static_cast<int>(kGameDaySeconds);
    // hour は hourを保持し、Text に渡すときに使う。
    const int hour = daySecond / 3600;
    // minute は minuteを保持し、Text に渡すときに使う。
    const int minute = (daySecond % 3600) / 60;

    // TextColoredを処理する。
    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【日時】");
    ImGui::SameLine();
    ImGui::Text(u8"%d日目 %s曜日 %02d:%02d", m_totalGameDay, kWeekdayNames[day], hour, minute);
    ImGui::Text(u8"町発展段階: %d", GetTownDevelopmentStage());

    if (m_activeMeal != MealId::None && m_mealBuffRemainingSeconds > 0.0f)
        ImGui::Text(u8"食事バフ: %s（残り %.1f日）", GetMealName(m_activeMeal),
            m_mealBuffRemainingSeconds / (30.0f * 60.0f));
    if (m_weekResetPending)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), u8"※次回潜行時に新しい週へ更新されます");
    }
}

// Homeを描画する。
void SceneNaraku::DrawHome()
{
    DrawTownFrame(u8"自宅 - 潜行準備", [this]()
    {
        if (m_webCampaign && ImGui::Button(u8"出撃する")) { StartDive(1); return; }
        ImGui::Text(u8"所持金: %d G", m_money);

        if (m_uniqueRelicReturned)
            ImGui::TextWrapped(u8"欲望の揺籃: 図鑑登録・実績解除済み / 物語の進行条件を達成");
        ImGui::Separator();

        // TextColoredを処理する。
        ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.3f, 1.0f), u8"【装備選択】");
        ImGui::Text(u8"頭装備:");

        // m_ownedHeadArmorの要素数分を順に処理する。各回で IDを積む。m_equippedHeadArmorを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_ownedHeadArmor.size(); ++i)
        {
            if (!m_ownedHeadArmor[i]) continue;
            // tier は tierを保持し、条件を満たすか判定するために使う。
            const ArmorTier tier = static_cast<ArmorTier>(i);
            ImGui::PushID(static_cast<int>(i));

            if (ImGui::RadioButton(GetArmorName(tier), m_equippedHeadArmor == tier)) { m_equippedHeadArmor = tier; SaveProgress(); }
            ImGui::SameLine();
            ImGui::TextDisabled(u8"%s", GetArmorEffectText(tier, true));
            ImGui::PopID();
        }

        // Textを処理する。
        ImGui::Text(u8"胴装備:");

        // m_ownedBodyArmorの要素数分を順に処理する。各回で IDを積む。m_equippedBodyArmorを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_ownedBodyArmor.size(); ++i)
        {
            if (!m_ownedBodyArmor[i]) continue;
            // tier は tierを保持し、条件を満たすか判定するために使う。
            const ArmorTier tier = static_cast<ArmorTier>(i);
            ImGui::PushID(100 + static_cast<int>(i));

            if (ImGui::RadioButton(GetArmorName(tier), m_equippedBodyArmor == tier)) { m_equippedBodyArmor = tier; SaveProgress(); }
            ImGui::SameLine();
            ImGui::TextDisabled(u8"%s", GetArmorEffectText(tier, false));
            ImGui::PopID();
        }

        // Textを処理する。
        ImGui::Text(u8"武器:");

        // m_ownedWeaponsの要素数分を順に処理する。各回で IDを積む。m_equippedWeaponを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_ownedWeapons.size(); ++i)
        {
            if (!m_ownedWeapons[i]) continue;
            // tier は tierを保持し、条件を満たすか判定するために使う。
            const WeaponTier tier = static_cast<WeaponTier>(i);
            ImGui::PushID(200 + static_cast<int>(i));

            if (ImGui::RadioButton(GetWeaponName(tier), m_equippedWeapon == tier)) { m_equippedWeapon = tier; SaveProgress(); }
            ImGui::SameLine();
            ImGui::TextDisabled(u8"%s", GetWeaponEffectText(tier));
            ImGui::PopID();
        }

        // Separatorを処理する。
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.3f, 1.0f), u8"【持ち込み品調整】");
        ImGui::Text(u8"食料  保管:%d  持込:%d", m_storedFoodCount, m_loadoutFoodCount);
        ImGui::SameLine();

        if (ImGui::SmallButton(u8"-##food")) { m_loadoutFoodCount = std::max(0, m_loadoutFoodCount - 1); SaveProgress(); }
        ImGui::SameLine();

        if (ImGui::SmallButton(u8"+##food")) { m_loadoutFoodCount = std::min(m_storedFoodCount, m_loadoutFoodCount + 1); SaveProgress(); }

        // Textを処理する。
        ImGui::Text(u8"加熱食料  保管:%d  持込:%d", m_storedHeatedFoodCount, m_loadoutHeatedFoodCount);
        ImGui::SameLine();

        if (ImGui::SmallButton(u8"-##heatedFood")) { m_loadoutHeatedFoodCount = std::max(0, m_loadoutHeatedFoodCount - 1); SaveProgress(); }
        ImGui::SameLine();

        if (ImGui::SmallButton(u8"+##heatedFood")) { m_loadoutHeatedFoodCount = std::min(m_storedHeatedFoodCount, m_loadoutHeatedFoodCount + 1); SaveProgress(); }

        // 描画 件数 Loadoutを用意する。
        // drawCountLoadout は draw 件数 Loadoutを保持し、処理対象の数や範囲を決めるために使う。
        auto drawCountLoadout = [this](const char* label, const char* id, int stored, int& loadout)
        {
            ImGui::Text(u8"%s  保管:%d  持込:%d", label, stored, loadout);
            ImGui::SameLine();
            // minus は minusを保持し、条件を満たすか判定するために使う。
            std::string minus = std::string("-##") + id;

            if (ImGui::SmallButton(minus.c_str())) { loadout = std::max(0, loadout - 1); SaveProgress(); }
            ImGui::SameLine();
            // plus は plusを保持し、条件を満たすか判定するために使う。
            std::string plus = std::string("+##") + id;

            if (ImGui::SmallButton(plus.c_str())) { loadout = std::min(stored, loadout + 1); SaveProgress(); }
        };
        drawCountLoadout(u8"行動食1号", "rationOne", m_storedRationOneCount, m_loadoutRationOneCount);
        drawCountLoadout(u8"見たことない魚", "rawFish", m_storedRawFishCount, m_loadoutRawFishCount);
        drawCountLoadout(u8"調理済みの魚", "cookedFish", m_storedCookedFishCount, m_loadoutCookedFishCount);
        // sizedFishNames は sizedFishNamesを保持し、string に渡すときに使う。
        static const char* sizedFishNames[] = { u8"魚（小）", u8"魚（中）", u8"魚（大）" };

        // sizeが3未満の範囲を順に処理する。各回で 描画 件数 Loadoutを処理する。
        for (int size = 0; size < 3; ++size)
        {
            // rawId は raw IDを保持し、drawCountLoadout に渡すときに使う。
            const std::string rawId = "rawSizedFish" + std::to_string(size);
            // cookedId は cooked IDを保持し、drawCountLoadout に渡すときに使う。
            const std::string cookedId = "cookedSizedFish" + std::to_string(size);
            drawCountLoadout((std::string(sizedFishNames[size]) + u8" 生").c_str(), rawId.c_str(),
                m_storedRawSizedFish[static_cast<size_t>(size)], m_loadoutRawSizedFish[static_cast<size_t>(size)]);
            drawCountLoadout((std::string(sizedFishNames[size]) + u8" 調理済み").c_str(), cookedId.c_str(),
                m_storedCookedSizedFish[static_cast<size_t>(size)], m_loadoutCookedSizedFish[static_cast<size_t>(size)]);
        }

        drawCountLoadout(u8"カートリッジ", "cartridge", m_storedCartridgeCount, m_loadoutCartridgeCount);

        // iがstatic_cast<int>(m_storedWaterBottles.size())未満の範囲を順に処理する。各回で IDを積む。進行状況を保存する。
        for (int i = 0; i < static_cast<int>(m_storedWaterBottles.size()); ++i)
        {
            WaterBottle& bottle = m_storedWaterBottles[static_cast<std::size_t>(i)];
            ImGui::PushID(700 + i);

            if (ImGui::Checkbox(u8"##bottleLoadout", &bottle.selectedForLoadout)) SaveProgress();
            ImGui::SameLine();
            ImGui::Text(u8"水筒%d %.0f/100（%s） 重量15", i + 1, bottle.amount, GetWaterQualityName(bottle.quality));
            ImGui::PopID();
        }

        // iがstatic_cast<int>(m_storedCookingKits.size())未満の範囲を順に処理する。各回で IDを積む。進行状況を保存する。
        for (int i = 0; i < static_cast<int>(m_storedCookingKits.size()); ++i)
        {
            CookingKit& kit = m_storedCookingKits[static_cast<std::size_t>(i)];
            ImGui::PushID(800 + i);

            if (ImGui::Checkbox(u8"##kitLoadout", &kit.selectedForLoadout)) SaveProgress();
            ImGui::SameLine();
            ImGui::Text(u8"料理セット%d 残り%d/5回 重量5", i + 1, kit.remainingUses);
            ImGui::PopID();
        }

        // iがstatic_cast<int>(m_storedPortableLights.size())未満の範囲を順に処理する。各回で IDを積む。進行状況を保存する。
        for (int i = 0; i < static_cast<int>(m_storedPortableLights.size()); ++i)
        {
            PortableLight& light = m_storedPortableLights[static_cast<std::size_t>(i)];
            ImGui::PushID(900 + i);

            if (ImGui::Checkbox(u8"##lightLoadout", &light.selectedForLoadout)) SaveProgress();
            ImGui::SameLine();
            ImGui::Text(u8"ライト%d %s 残り%.0f秒 重量5", i + 1,
                light.broken ? u8"（破損）" : "", light.remainingSeconds);
            ImGui::PopID();
        }

        // iがstatic_cast<std::size_t>(RelicType::Count)未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
        for (std::size_t i = 0; i < static_cast<std::size_t>(RelicType::Count); ++i)
        {
            // type は typeを保持し、CountStoredRelics に渡すときに使う。
            const RelicType type = static_cast<RelicType>(i);
            ImGui::PushID(300 + static_cast<int>(i));
            // storedCount は CountStoredRelics から取得した stored 件数。Text に渡すときに使う。
            const int storedCount = CountStoredRelics(type);
            ImGui::Text(u8"%s  保管:%d  持込:%d", GetRelicTypeName(type), storedCount, m_loadoutRelics[i]);
            ImGui::SameLine();

            if (ImGui::SmallButton("-")) { m_loadoutRelics[i] = std::max(0, m_loadoutRelics[i] - 1); SaveProgress(); }
            ImGui::SameLine();

            if (ImGui::SmallButton("+")) { m_loadoutRelics[i] = std::min(storedCount, m_loadoutRelics[i] + 1); SaveProgress(); }
            ImGui::PopID();
        }

        // loadoutWeightを用意する。
        // loadoutWeight は loadoutWeightを作業値として保持し、処理中に更新する。
        float loadoutWeight = 10.0f + static_cast<float>(m_loadoutFoodCount + m_loadoutHeatedFoodCount);
        loadoutWeight += static_cast<float>(m_loadoutRationOneCount) * kRationOneWeight;
        loadoutWeight += static_cast<float>(m_loadoutRawFishCount + m_loadoutCookedFishCount) * kUnknownFishWeight;

        // m_loadoutRawSizedFishの要素数分を順に処理する。各回で loadoutWeightを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (size_t i = 0; i < m_loadoutRawSizedFish.size(); ++i)
            loadoutWeight += static_cast<float>(m_loadoutRawSizedFish[i] + m_loadoutCookedSizedFish[i]) * kSizedFishWeights[i];
        loadoutWeight += static_cast<float>(m_loadoutCartridgeCount) * kCartridgeWeight;
        loadoutWeight += static_cast<float>(std::count_if(m_storedWaterBottles.begin(), m_storedWaterBottles.end(),
            [](const WaterBottle& bottle) { return bottle.selectedForLoadout; })) * kWaterBottleWeight;
        loadoutWeight += static_cast<float>(std::count_if(m_storedCookingKits.begin(), m_storedCookingKits.end(),
            [](const CookingKit& kit) { return kit.selectedForLoadout; })) * kCookingKitWeight;
        loadoutWeight += static_cast<float>(std::count_if(m_storedPortableLights.begin(), m_storedPortableLights.end(),
            [](const PortableLight& light) { return light.selectedForLoadout; })) * kPortableLightWeight;
        // iがstatic_cast<std::size_t>(RelicType::Count)未満の範囲を順に処理する。各回で loadoutWeightを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < static_cast<std::size_t>(RelicType::Count); ++i)
        {
            // type は typeを保持し、CountStoredRelics に渡すときに使う。
            const RelicType type = static_cast<RelicType>(i);
            loadoutWeight += GetRelicWeight(type) * static_cast<float>(m_loadoutRelics[i]);
        }

        // maxWeight は GetMaxWeight から取得した 最大 Weight。後続の計算や参照に使う。
        const float maxWeight = GetMaxWeight();

        // Separatorを処理する。
        ImGui::Separator();

        if (ImGui::Button(u8"任意保存", ImVec2(120.0f, 0.0f)))
            ShowCenterNotification(SaveProgress() ? u8"保存しました。" : u8"保存に失敗しました。");
    });
}

// General 商店を描画する。
void SceneNaraku::DrawGeneralShop()
{
    DrawTownFrame(u8"商店", [this]()
    {
        ImGui::Text(u8"所持金: %d G", m_money);
        ImGui::Separator();

        // 条件 (NarakuUi::BeginTabBar("ShopTabs")) を確認する。
        if (NarakuUi::BeginTabBar("ShopTabs"))
        {
            if (ImGui::BeginTabItem(u8"購入"))
            {
                ImGui::Spacing();
                // drawBuyRow は draw Buy 行を保持し、関連する処理で状態や値を参照するために使う。
                auto drawBuyRow = [this](const char* name, int price, const char* desc, ShopTransactionMode mode, RelicType rType = RelicType::CashLow)
                {
                    ImGui::Text(u8"%s  %d G", name, price);

                    if (desc != nullptr && desc[0] != '\0')
                    {
                        ImGui::TextDisabled(u8"  %s", desc);
                    }

                    ImGui::SameLine();
                    // btnLabel は btnLabelを保持し、条件を満たすか判定するために使う。
                    char btnLabel[64];
                    std::snprintf(btnLabel, sizeof(btnLabel), u8"購入##%s", name);
                    // maxAffordable は 最大 Affordableを保持し、BeginDisabled に渡すときに使う。
                    const int maxAffordable = price > 0 ? (m_money / price) : 0;
                    ImGui::BeginDisabled(maxAffordable <= 0);

                    if (ImGui::SmallButton(btnLabel))
                    {
                        m_shopTransaction.mode = mode;
                        m_shopTransaction.relicType = rType;
                        m_shopTransaction.itemName = name;
                        m_shopTransaction.unitPrice = price;
                        m_shopTransaction.maxCount = maxAffordable;
                        m_shopTransaction.count = 1;
                        m_shopTransaction.openModal = true;
                    }

                    ImGui::EndDisabled();
                    ImGui::Separator();
                };

                // 描画 Buy Rowを処理する。
                drawBuyRow(u8"食料", kFoodPrice, u8"重量1 / HP+20 / 満腹度+10 / 水分+75", ShopTransactionMode::BuyFood);
                drawBuyRow(u8"水筒", kWaterBottlePrice, u8"重量15 / 容量100", ShopTransactionMode::BuyWaterBottle);
                drawBuyRow(u8"料理セット", kCookingKitPrice, u8"重量5 / 5回使用", ShopTransactionMode::BuyCookingKit);
                drawBuyRow(u8"ライト", kPortableLightPrice, u8"重量5 / 点灯可能時間15分", ShopTransactionMode::BuyPortableLight);

                // shopTypes[]を用意する。
                // shopTypes は shopTypesを保持し、GetRelicTypeName に渡すときに使う。
                const RelicType shopTypes[] = { RelicType::ArmamentUpgrade, RelicType::WeaponUpgrade, RelicType::ArmorUpgrade };
                // shopPrices は shopPricesを保持し、drawBuyRow に渡すときに使う。
                const int shopPrices[] = { 600, 700, 700 };

                // iが3未満の範囲を順に処理する。各回で 描画 Buy Rowを処理する。
                for (int i = 0; i < 3; ++i)
                {
                    drawBuyRow(GetRelicTypeName(shopTypes[i]), shopPrices[i], u8"強化用遺物素材", ShopTransactionMode::BuyRelic, shopTypes[i]);
                }

                // タブ アイテムを終える。
                ImGui::EndTabItem();
            }

            // 条件 (ImGui::BeginTabItem(u8"売却")) を確認する。
            if (ImGui::BeginTabItem(u8"売却"))
            {
                ImGui::Spacing();
                // hasSellable は hasSellableのフラグ。条件分岐の切り替えに使う。
                bool hasSellable = false;

                if (m_webTerrainTrial)
                {
                    // 継続条件 it != m_inventory.end() を満たす間繰り返す。各回で hasSellableを更新する。IDを積む。
                    for (auto it = m_inventory.begin(); it != m_inventory.end(); ++it)
                    {
                        if (!IsRelicSellable(*it)) continue;
                        hasSellable = true;
                        ImGui::PushID(static_cast<int>(it - m_inventory.begin()));
                        ImGui::Text(u8"%s  %d G", GetRelicDisplayName(*it), it->value);
                        ImGui::SameLine();
                        // sold は soldのフラグ。条件分岐の切り替えに使う。
                        const bool sold = ImGui::SmallButton(u8"売却");
                        ImGui::PopID();

                        if (sold)
                        {
                            m_money += it->value;
                            m_inventory.erase(it);
                            m_selectedInventory = -1;
                            break;
                        }
                    }
                }

                // iがstatic_cast<std::size_t>(RelicType::Count)未満の範囲を順に処理する。各回で hasSellableを更新する。Textを処理する。
                for (std::size_t i = 0; i < static_cast<std::size_t>(RelicType::Count); ++i)
                {
                    // type は typeを保持し、処理結果として呼び出し元へ返す。
                    const RelicType type = static_cast<RelicType>(i);
                    // count は 件数を保持し、条件を満たすか判定するために使う。
                    const int count = static_cast<int>(std::count_if(m_storedInventory.begin(), m_storedInventory.end(),
                        [type, this](const RelicItem& item) { return item.type == type && IsRelicSellable(item); }));
                    if (count <= 0) continue;
                    hasSellable = true;

                    // sellItを用意する。
                    // sellIt は find_if から取得した sellIt。後続の計算や参照に使う。
                    auto sellIt = std::find_if(m_storedInventory.begin(), m_storedInventory.end(),
                        [type, this](const RelicItem& item) { return item.type == type && IsRelicSellable(item); });
                    // saleValue は sale 値を保持し、Text に渡すときに使う。
                    const int saleValue = sellIt != m_storedInventory.end() ? sellIt->value : 0;

                    // Textを処理する。
                    ImGui::Text(u8"%s (所持: %d個)  1個 %d G", GetRelicTypeName(type), count, saleValue);
                    ImGui::SameLine();
                    // btnLabel は btnLabelを保持し、条件を満たすか判定するために使う。
                    char btnLabel[64];
                    std::snprintf(btnLabel, sizeof(btnLabel), u8"売却##relic%d", static_cast<int>(i));

                    if (ImGui::SmallButton(btnLabel))
                    {
                        m_shopTransaction.mode = ShopTransactionMode::SellRelic;
                        m_shopTransaction.relicType = type;
                        m_shopTransaction.itemName = GetRelicTypeName(type);
                        m_shopTransaction.unitPrice = saleValue;
                        m_shopTransaction.maxCount = count;
                        m_shopTransaction.count = 1;
                        m_shopTransaction.openModal = true;
                    }

                    ImGui::Separator();
                }

                // usable 照明 件数を用意する。
                // usableLightCount は usable 光 件数を保持し、条件を満たすか判定するために使う。
                const int usableLightCount = static_cast<int>(std::count_if(
                    m_storedPortableLights.begin(), m_storedPortableLights.end(),
                    [](const PortableLight& light) { return !light.broken; }));
                // brokenLightCount は broken 光 件数を保持し、条件を満たすか判定するために使う。
                const int brokenLightCount = static_cast<int>(m_storedPortableLights.size()) - usableLightCount;

                if (usableLightCount > 0 || brokenLightCount > 0) hasSellable = true;
                // openLightSale は 開く 光 Saleを保持し、関連する処理で状態や値を参照するために使う。
                auto openLightSale = [this](const char* name, int count, int price, ShopTransactionMode mode)
                {
                    if (count <= 0) return;
                    ImGui::PushID(static_cast<int>(mode));
                    ImGui::Text(u8"%s (所持: %d個)  1個 %d G", name, count, price);
                    ImGui::SameLine();

                    if (ImGui::SmallButton(u8"売却"))
                    {
                        m_shopTransaction.mode = mode;
                        m_shopTransaction.itemName = name;
                        m_shopTransaction.unitPrice = price;
                        m_shopTransaction.maxCount = count;
                        m_shopTransaction.count = 1;
                        m_shopTransaction.openModal = true;
                    }

                    ImGui::Separator();
                    ImGui::PopID();
                };
                openLightSale(u8"ライト", usableLightCount, kPortableLightSellPrice,
                    ShopTransactionMode::SellPortableLight);
                openLightSale(u8"ライト（破損）", brokenLightCount, kBrokenPortableLightSellPrice,
                    ShopTransactionMode::SellBrokenPortableLight);

                // 条件 (!hasSellable) を確認する。
                if (!hasSellable)
                {
                    ImGui::TextDisabled(u8"売却できる遺物はありません。");
                }

                ImGui::Spacing();
                ImGui::TextDisabled(u8"※食料は売却できません。");

                // タブ アイテムを終える。
                ImGui::EndTabItem();
            }

            // タブ Barを終える。
            ImGui::EndTabBar();
        }
    });
}

// 商店 Transaction Modalを描画する。
void SceneNaraku::DrawShopTransactionModal()
{
    if (m_shopTransaction.openModal)
    {
        ImGui::OpenPopup(u8"取引個数選択##ShopModal");
        m_shopTransaction.openModal = false;
    }

    // Next ウィンドウ サイズを設定する。
    ImGui::SetNextWindowSize(ImVec2(460.0f, 320.0f), ImGuiCond_Always);

    if (NarakuUi::BeginPopupModal(u8"取引個数選択##ShopModal", nullptr, ImGuiWindowFlags_NoResize))
    {
        // isBuy は isBuyのフラグ。条件分岐の切り替えに使う。
        const bool isBuy = m_shopTransaction.mode != ShopTransactionMode::SellRelic &&
            m_shopTransaction.mode != ShopTransactionMode::SellPortableLight &&
            m_shopTransaction.mode != ShopTransactionMode::SellBrokenPortableLight;
        ImGui::Text(u8"【%s】 %s", isBuy ? u8"購入" : u8"売却", m_shopTransaction.itemName.c_str());
        ImGui::Text(u8"単価: %d G  /  %s可能上限: %d 個",
            m_shopTransaction.unitPrice, isBuy ? u8"購入" : u8"売却", m_shopTransaction.maxCount);
        ImGui::Separator();

        // clampQuantityを用意する。
        auto clampQuantity = [this](int value) -> int {
            // upper は upperを保持し、処理結果として呼び出し元へ返す。
            const int upper = std::max(1, m_shopTransaction.maxCount);
            return std::max(1, std::min(value, upper));
        };

        // Textを処理する。
        ImGui::Text(u8"数量:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);

        if (ImGui::InputInt("##ShopQuantity", &m_shopTransaction.count))
        {
            m_shopTransaction.count = clampQuantity(m_shopTransaction.count);
        }

        // deltas[]を用意する。
        // deltas は deltasを保持し、snprintf に渡すときに使う。
        const int deltas[] = { -100, -10, -1, 1, 10, 100 };

        // iが6未満の範囲を順に処理する。各回で Same 線を処理する。snprintfを処理する。
        for (int i = 0; i < 6; ++i)
        {
            if (i > 0) ImGui::SameLine();
            // btnText は btn テキストを保持し、条件を満たすか判定するために使う。
            char btnText[16];
            std::snprintf(btnText, sizeof(btnText), "%+d", deltas[i]);

            if (ImGui::Button(btnText, ImVec2(58.0f, 0.0f)))
            {
                m_shopTransaction.count = clampQuantity(m_shopTransaction.count + deltas[i]);
            }
        }

        // Spacingを処理する。
        ImGui::Spacing();
        ImGui::Separator();

        // totalCostを用意する。
        // totalCost は totalCostを保持し、Text に渡すときに使う。
        const int totalCost = m_shopTransaction.count * m_shopTransaction.unitPrice;
        // expectedMoney は 期待 所持金を保持し、Text に渡すときに使う。
        const int expectedMoney = isBuy ? (m_money - totalCost) : (m_money + totalCost);
        ImGui::Text(u8"合計金額: %d G", totalCost);
        ImGui::Text(u8"所持金  : %d G  →  %d G (%s%d G)",
            m_money, expectedMoney, isBuy ? "-" : "+", totalCost);

        // Spacingを処理する。
        ImGui::Spacing();
        ImGui::Separator();

        // canExecuteを用意する。
        // canExecute は canExecuteのフラグ。BeginDisabled に渡す判定値として使う。
        const bool canExecute = (m_shopTransaction.maxCount > 0) &&
                                (m_shopTransaction.count >= 1) &&
                                (m_shopTransaction.count <= m_shopTransaction.maxCount) &&
                                (!isBuy || m_money >= totalCost);

        // Disabledを開始する。
        ImGui::BeginDisabled(!canExecute);

        if (ImGui::Button(isBuy ? u8"購入する" : u8"売却する", ImVec2(150.0f, 0.0f)))
        {
            ExecuteShopTransaction();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndDisabled();

        // Same 線を処理する。
        ImGui::SameLine();

        if (NarakuUi::BackButton(u8"キャンセル", ImVec2(100.0f, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }

        // Popupを終える。
        ImGui::EndPopup();
    }
}

// m_moneyを更新する。((m_webTerrainTrial && !m_webCampaign) ? m_foodCount : m_storedFoodCount)を更新する。
void SceneNaraku::ExecuteShopTransaction()
{
    // count は 件数を保持し、条件を満たすか判定するために使う。
    const int count = m_shopTransaction.count;

    if (count <= 0) return;

    // totalCostを用意する。
    // totalCost は totalCostを保持し、条件を満たすか判定するために使う。
    const int totalCost = count * m_shopTransaction.unitPrice;

    // (m_shopTransaction.mode) に応じて ShopTransactionMode::BuyFood と ShopTransactionMode::BuyWaterBottle と ShopTransactionMode::BuyCookingKit と ShopTransactionMode::BuyPortableLight と ShopTransactionMode::BuyRelic などの処理を振り分ける。
    switch (m_shopTransaction.mode)
    {
    case ShopTransactionMode::BuyFood:
        if (m_money >= totalCost)
        {
            m_money -= totalCost;
            ((m_webTerrainTrial && !m_webCampaign) ? m_foodCount : m_storedFoodCount) += count;
            SaveProgress();
            ShowCenterNotification(u8"食料を購入しました。");
        }

        break;

    case ShopTransactionMode::BuyWaterBottle:
        if (m_money >= totalCost)
        {
            m_money -= totalCost;

            // iがcount未満の範囲を順に処理する。各回で push_backを処理する。
            for (int i = 0; i < count; ++i)
            {
                ((m_webTerrainTrial && !m_webCampaign) ? m_waterBottles : m_storedWaterBottles).push_back(WaterBottle());
            }

            SaveProgress();
            ShowCenterNotification(u8"水筒を購入しました。");
        }

        break;

    case ShopTransactionMode::BuyCookingKit:
        if (m_money >= totalCost)
        {
            m_money -= totalCost;

            // iがcount未満の範囲を順に処理する。各回で push_backを処理する。
            for (int i = 0; i < count; ++i)
            {
                ((m_webTerrainTrial && !m_webCampaign) ? m_cookingKits : m_storedCookingKits).push_back(CookingKit());
            }

            SaveProgress();
            ShowCenterNotification(u8"料理セットを購入しました。");
        }

        break;

    case ShopTransactionMode::BuyPortableLight:
        if (m_money >= totalCost)
        {
            m_money -= totalCost;
            auto& lights = (m_webTerrainTrial && !m_webCampaign) ? m_portableLights : m_storedPortableLights;

            // iがcount未満の範囲を順に処理する。各回で push_backを処理する。
            for (int i = 0; i < count; ++i) lights.push_back(PortableLight());
            SaveProgress();
            ShowCenterNotification(u8"ライトを購入しました。");
        }

        break;

    case ShopTransactionMode::BuyRelic:
        if (m_money >= totalCost)
        {
            m_money -= totalCost;
            // typeIndex は type インデックスを保持し、配列や一覧の参照位置を指定する。
            const std::size_t typeIndex = static_cast<std::size_t>(m_shopTransaction.relicType);

            // iがcount未満の範囲を順に処理する。各回で item.stabilizedを更新する。push_backを処理する。
            for (int i = 0; i < count; ++i)
            {
                // item は CreateRelic から取得した アイテム。処理に合わせて更新する。
                RelicItem item = CreateRelic(m_shopTransaction.relicType, GetRelicTypeName(m_shopTransaction.relicType));
                item.stabilized = true;
                m_storedInventory.push_back(item);
            }

            m_identifiedRelics[typeIndex] = true;
            SaveProgress();
            ShowCenterNotification(u8"遺物を購入しました。");
        }

        break;

    case ShopTransactionMode::SellRelic:
    {
        m_money += totalCost;
        // remainingToSell は remainingToSellを作業値として保持し、処理中に更新する。
        int remainingToSell = count;
        // rType は rTypeを保持し、条件を満たすか判定するために使う。
        const RelicType rType = m_shopTransaction.relicType;

        // 継続条件 it != m_storedInventory.end() && remainingToSell > 0 を満たす間繰り返す。各回で itを更新する。
        // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (auto it = m_storedInventory.begin(); it != m_storedInventory.end() && remainingToSell > 0;)
        {
            if (it->type == rType && IsRelicSellable(*it))
            {
                it = m_storedInventory.erase(it);
                --remainingToSell;
            }
            else
            {
                ++it;
            }
        }

        // typeIndex は type インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t typeIndex = static_cast<std::size_t>(rType);
        m_loadoutRelics[typeIndex] = std::min(m_loadoutRelics[typeIndex], CountStoredRelics(rType));
        SaveProgress();
        ShowCenterNotification(u8"遺物を売却しました。");
        break;
    }

    case ShopTransactionMode::SellPortableLight:
    case ShopTransactionMode::SellBrokenPortableLight:
    {
        // sellBroken は sellBrokenのフラグ。条件分岐の切り替えに使う。
        const bool sellBroken = m_shopTransaction.mode == ShopTransactionMode::SellBrokenPortableLight;
        // remaining は remainingを作業値として保持し、処理中に更新する。
        int remaining = count;

        // 継続条件 it != m_storedPortableLights.end() && remaining > 0 を満たす間繰り返す。各回で itを更新する。
        // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (auto it = m_storedPortableLights.begin(); it != m_storedPortableLights.end() && remaining > 0;)
        {
            if (it->broken == sellBroken) { it = m_storedPortableLights.erase(it); --remaining; }
            else ++it;
        }

        m_money += (count - remaining) * m_shopTransaction.unitPrice;
        SaveProgress();
        ShowCenterNotification(u8"ライトを売却しました。");
        break;
    }

    default:
        break;
    }
}

// Armoryを描画する。
void SceneNaraku::DrawArmory()
{
    // armorDiscountPrices は armorDiscountPricesを保持し、Text に渡すときに使う。
    static const int armorDiscountPrices[][2] = { { 10, 15 }, { 150, 200 }, { 200, 300 }, { 250, 350 }, { 350, 400 }, { 5000, 6000 } };
    // armorMoneyPrices は armor 所持金 Pricesを保持し、Text に渡すときに使う。
    static const int armorMoneyPrices[][2] = { { 10, 15 }, { 150, 200 }, { 1000, 1500 }, { 1250, 1750 }, { 1750, 2000 }, { 25000, 30000 } };
    // armorArmamentCosts は armorArmamentCostsを保持し、Text に渡すときに使う。
    static const int armorArmamentCosts[][2] = { { 0, 0 }, { 0, 0 }, { 3, 4 }, { 4, 6 }, { 7, 10 }, { 17, 19 } };
    // armorMaterialCosts は armor マテリアル Costsを保持し、Text に渡すときに使う。
    static const int armorMaterialCosts[][2] = { { 0, 0 }, { 0, 0 }, { 5, 7 }, { 7, 9 }, { 5, 7 }, { 15, 19 } };
    // weaponDiscountPrices は weaponDiscountPricesを保持し、Text に渡すときに使う。
    static const int weaponDiscountPrices[] = { 5, 500, 1250, 1500, 5000 };
    // weaponMoneyPrices は weapon 所持金 Pricesを保持し、BulletText に渡すときに使う。
    static const int weaponMoneyPrices[] = { 5, 500, 1250, 1500, 25000 };
    // weaponArmamentCosts は weaponArmamentCostsを保持し、Text に渡すときに使う。
    static const int weaponArmamentCosts[] = { 0, 0, 0, 0, 11 };
    // weaponMaterialCosts は weapon マテリアル Costsを保持し、Text に渡すときに使う。
    static const int weaponMaterialCosts[] = { 0, 0, 0, 0, 21 };

    // 地上施設 フレームを描画する。
    DrawTownFrame(u8"武具屋", [this]()
    {
        ImGui::Text(u8"所持金: %d G", m_money);
        ImGui::Text(u8"所持素材  武具強化:%d  武器強化:%d  防具強化:%d",
            CountStoredRelics(RelicType::ArmamentUpgrade),
            CountStoredRelics(RelicType::WeaponUpgrade),
            CountStoredRelics(RelicType::ArmorUpgrade));
        ImGui::Separator();

        // 条件 (NarakuUi::BeginTabBar("ArmoryCategoryTabs")) を確認する。
        if (NarakuUi::BeginTabBar("ArmoryCategoryTabs"))
        {
            // === 防具タブ ===
            if (ImGui::BeginTabItem(u8"防具"))
            {
                if (ImGui::BeginTable("ArmorSplitTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
                {
                    ImGui::TableSetupColumn("ArmorList", ImGuiTableColumnFlags_WidthStretch, 0.46f);
                    ImGui::TableSetupColumn("ArmorDetail", ImGuiTableColumnFlags_WidthStretch, 0.54f);
                    ImGui::TableNextRow();

                    // --- 左側: 商品一覧 ---
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.3f, 1.0f), u8"【防具一覧】");
                    ImGui::Separator();

                    // 条件 (ImGui::BeginChild("ArmorListChild", ImVec2(0.0f, 480.0f), false)) を確認する。
                    if (ImGui::BeginChild("ArmorListChild", ImVec2(0.0f, 480.0f), false))
                    {
                        // iがstatic_cast<std::size_t>(ArmorTier::Unknown)未満の範囲を順に処理する。各回で IDを積む。snprintfを処理する。
                        for (std::size_t i = 0; i < static_cast<std::size_t>(ArmorTier::Unknown); ++i)
                        {
                            // tier は tierを保持し、GetArmorName に渡すときに使う。
                            const ArmorTier tier = static_cast<ArmorTier>(i);
                            // headOwned は headOwnedのフラグ。対象の状態を表すために使う。
                            const bool headOwned = m_ownedHeadArmor[i];
                            // bodyOwned は bodyOwnedのフラグ。対象の状態を表すために使う。
                            const bool bodyOwned = m_ownedBodyArmor[i];
                            // isSelected は is 選択のフラグ。条件分岐の切り替えに使う。
                            const bool isSelected = (m_armoryUI.selectedArmorIndex == static_cast<int>(i));

                            // IDを積む。
                            ImGui::PushID(static_cast<int>(i));

                            // * statusTextを用意する。
                            // statusText は status テキストを保持し、snprintf に渡すときに使う。
                            const char* statusText = (headOwned && bodyOwned) ? u8" [一式所有]" :
                                                     (headOwned ? u8" [頭所有]" :
                                                     (bodyOwned ? u8" [胴所有]" : ""));
                            // itemHeader は アイテム Headerを保持し、条件を満たすか判定するために使う。
                            char itemHeader[128];
                            std::snprintf(itemHeader, sizeof(itemHeader), "%s%s", GetArmorName(tier), statusText);

                            // 条件 (ImGui::Selectable(itemHeader, isSelected)) を確認する。
                            if (ImGui::Selectable(itemHeader, isSelected))
                            {
                                m_armoryUI.selectedArmorIndex = static_cast<int>(i);
                            }

                            // 条件 (ImGui::SmallButton(u8"購入")) を確認する。
                            if (ImGui::SmallButton(u8"購入"))
                            {
                                m_armoryUI.selectedArmorIndex = static_cast<int>(i);
                                m_armoryUI.modalArmorTier = static_cast<int>(i);
                                m_armoryUI.modalIsWeapon = false;
                                m_armoryUI.modalArmorSlot = (!headOwned) ? 0 : 1;
                                m_armoryUI.openPurchaseModal = true;
                            }

                            ImGui::SameLine();

                            if (ImGui::SmallButton(u8"情報を見る"))
                            {
                                m_armoryUI.selectedArmorIndex = static_cast<int>(i);
                            }

                            ImGui::Separator();
                            ImGui::PopID();
                        }
                    }

                    ImGui::EndChild();

                    // --- 右側: 選択商品の効果・ステータス上昇量・購入条件 ---
                    ImGui::TableSetColumnIndex(1);
                    // selIndex は sel インデックスを保持し、配列や一覧の参照位置を指定する。
                    const std::size_t selIndex = static_cast<std::size_t>(std::max(0, std::min(m_armoryUI.selectedArmorIndex, static_cast<int>(ArmorTier::Unknown) - 1)));
                    // selTier は selTierを保持し、条件を満たすか判定するために使う。
                    const ArmorTier selTier = static_cast<ArmorTier>(selIndex);

                    // TextColoredを処理する。
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【%s の詳細情報】", GetArmorName(selTier));
                    ImGui::Separator();

                    // 条件 (ImGui::BeginChild("ArmorDetailChild", ImVec2(0.0f, 480.0f), false)) を確認する。
                    if (ImGui::BeginChild("ArmorDetailChild", ImVec2(0.0f, 480.0f), false))
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 部位効果");
                        ImGui::BulletText(u8"頭: %s", GetArmorEffectText(selTier, true));
                        ImGui::BulletText(u8"胴: %s", GetArmorEffectText(selTier, false));
                        ImGui::Spacing();

                        // TextColoredを処理する。
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 装備時のステータス上昇・性能");

                        // (selTier) に応じて ArmorTier::Leather と ArmorTier::Iron と ArmorTier::RelicCovered と ArmorTier::RelicHardened と ArmorTier::RelicEnhanced などの処理を振り分ける。
                        switch (selTier)
                        {
                        case ArmorTier::Leather:
                            ImGui::BulletText(u8"頭: 重量 5 / 防御倍率 5%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 8 / 防御倍率 10%% 軽減");
                            ImGui::TextDisabled(u8"  序盤探索向けの軽量な防具。");
                            break;
                        case ArmorTier::Iron:
                            ImGui::BulletText(u8"頭: 重量 12 / 防御倍率 15%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 18 / 防御倍率 25%% 軽減");
                            ImGui::TextDisabled(u8"  頑丈な金属防具。物理防御に優れるが重量が増加。");
                            break;
                        case ArmorTier::RelicCovered:
                            ImGui::BulletText(u8"頭: 重量 6 / 防御倍率 25%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 10 / 防御倍率 35%% 軽減");
                            ImGui::TextDisabled(u8"  遺物の薄膜で保護された防具。軽量かつ高耐久。");
                            break;
                        case ArmorTier::RelicHardened:
                            ImGui::BulletText(u8"頭: 重量 15 / 防御倍率 35%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 22 / 防御倍率 45%% 軽減");
                            ImGui::TextDisabled(u8"  遺物硬化処理により重撃・突進に耐える強固な装甲。");
                            break;
                        case ArmorTier::RelicEnhanced:
                            ImGui::BulletText(u8"頭: 重量 8 / 防御倍率 45%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 12 / 防御倍率 55%% 軽減");
                            ImGui::TextDisabled(u8"  深層探窟家向けの超高密度強化装甲。");
                            break;
                        case ArmorTier::Relic:
                            ImGui::BulletText(u8"頭: 重量 10 / 防御倍率 60%% 軽減");
                            ImGui::BulletText(u8"胴: 重量 15 / 防御倍率 70%% 軽減");
                            ImGui::TextColored(ImVec4(0.85f, 0.6f, 1.0f, 1.0f),
                                u8"★一式セット効果: 重量+100%% / 歩行+20%% / 走行+100%% / HP毎秒+2 / 攻撃+50%% / 防御+75%% / 採掘+50%%");
                            break;
                        default:
                            break;
                        }

                        ImGui::Spacing();

                        // TextColoredを処理する。
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 購入に必要なコスト");
                        // hasMaterialPlan は has マテリアル Planのフラグ。条件分岐の切り替えに使う。
                        const bool hasMaterialPlan = (armorArmamentCosts[selIndex][0] > 0 || armorMaterialCosts[selIndex][0] > 0 ||
                                                      armorArmamentCosts[selIndex][1] > 0 || armorMaterialCosts[selIndex][1] > 0);
                        if (hasMaterialPlan)
                        {
                            ImGui::BulletText(u8"遺物併用（割引価格）:");
                            ImGui::Text(u8"  頭: %d G (武具遺物 %d個 / 防具遺物 %d個)",
                                armorDiscountPrices[selIndex][0], armorArmamentCosts[selIndex][0], armorMaterialCosts[selIndex][0]);
                            ImGui::Text(u8"  胴: %d G (武具遺物 %d個 / 防具遺物 %d個)",
                                armorDiscountPrices[selIndex][1], armorArmamentCosts[selIndex][1], armorMaterialCosts[selIndex][1]);
                        }
                        else
                        {
                            ImGui::BulletText(u8"素材不要（金のみで購入可能）");
                        }

                        ImGui::BulletText(u8"金のみで購入:");
                        ImGui::Text(u8"  頭: %d G / 胴: %d G", armorMoneyPrices[selIndex][0], armorMoneyPrices[selIndex][1]);

                        // Spacingを処理する。
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 現在の所有状況");
                        ImGui::BulletText(u8"頭: %s", m_ownedHeadArmor[selIndex] ? u8"所有済み" : u8"未所有");
                        ImGui::BulletText(u8"胴: %s", m_ownedBodyArmor[selIndex] ? u8"所有済み" : u8"未所有");
                    }

                    ImGui::EndChild();

                    // Tableを終える。
                    ImGui::EndTable();
                }

                ImGui::EndTabItem();
            }

            // === 武器タブ ===
            if (ImGui::BeginTabItem(u8"武器"))
            {
                if (ImGui::BeginTable("WeaponSplitTable", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
                {
                    ImGui::TableSetupColumn("WeaponList", ImGuiTableColumnFlags_WidthStretch, 0.46f);
                    ImGui::TableSetupColumn("WeaponDetail", ImGuiTableColumnFlags_WidthStretch, 0.54f);
                    ImGui::TableNextRow();

                    // --- 左側: 商品一覧 ---
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.3f, 1.0f), u8"【武器一覧】");
                    ImGui::Separator();

                    // 条件 (ImGui::BeginChild("WeaponListChild", ImVec2(0.0f, 480.0f), false)) を確認する。
                    if (ImGui::BeginChild("WeaponListChild", ImVec2(0.0f, 480.0f), false))
                    {
                        // iがstatic_cast<std::size_t>(WeaponTier::Unknown)未満の範囲を順に処理する。各回で IDを積む。snprintfを処理する。
                        for (std::size_t i = 0; i < static_cast<std::size_t>(WeaponTier::Unknown); ++i)
                        {
                            // tier は tierを保持し、GetArmorName に渡すときに使う。
                            const WeaponTier tier = static_cast<WeaponTier>(i);
                            // owned は ownedのフラグ。snprintf に渡す判定値として使う。
                            const bool owned = m_ownedWeapons[i];
                            // isSelected は is 選択のフラグ。条件分岐の切り替えに使う。
                            const bool isSelected = (m_armoryUI.selectedWeaponIndex == static_cast<int>(i));

                            // IDを積む。
                            ImGui::PushID(100 + static_cast<int>(i));

                            // アイテム Headerを用意する。
                            // itemHeader は アイテム Headerを保持し、条件を満たすか判定するために使う。
                            char itemHeader[128];
                            std::snprintf(itemHeader, sizeof(itemHeader), "%s%s", GetWeaponName(tier), owned ? u8" [所有済み]" : "");

                            // 条件 (ImGui::Selectable(itemHeader, isSelected)) を確認する。
                            if (ImGui::Selectable(itemHeader, isSelected))
                            {
                                m_armoryUI.selectedWeaponIndex = static_cast<int>(i);
                            }

                            // 条件 (ImGui::SmallButton(u8"購入")) を確認する。
                            if (ImGui::SmallButton(u8"購入"))
                            {
                                m_armoryUI.selectedWeaponIndex = static_cast<int>(i);
                                m_armoryUI.modalWeaponTier = static_cast<int>(i);
                                m_armoryUI.modalIsWeapon = true;
                                m_armoryUI.openPurchaseModal = true;
                            }

                            ImGui::SameLine();

                            if (ImGui::SmallButton(u8"情報を見る"))
                            {
                                m_armoryUI.selectedWeaponIndex = static_cast<int>(i);
                            }

                            ImGui::Separator();
                            ImGui::PopID();
                        }
                    }

                    ImGui::EndChild();

                    // --- 右側: 選択商品の効果・ステータス上昇量・購入条件 ---
                    ImGui::TableSetColumnIndex(1);
                    // selIndex は sel インデックスを保持し、配列や一覧の参照位置を指定する。
                    const std::size_t selIndex = static_cast<std::size_t>(std::max(0, std::min(m_armoryUI.selectedWeaponIndex, static_cast<int>(WeaponTier::Unknown) - 1)));
                    // selTier は selTierを保持し、条件を満たすか判定するために使う。
                    const WeaponTier selTier = static_cast<WeaponTier>(selIndex);

                    // TextColoredを処理する。
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【%s の詳細情報】", GetWeaponName(selTier));
                    ImGui::Separator();

                    // 条件 (ImGui::BeginChild("WeaponDetailChild", ImVec2(0.0f, 480.0f), false)) を確認する。
                    if (ImGui::BeginChild("WeaponDetailChild", ImVec2(0.0f, 480.0f), false))
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 武器効果");
                        ImGui::BulletText(u8"%s", GetWeaponEffectText(selTier));
                        ImGui::Spacing();

                        // TextColoredを処理する。
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 装備時のステータス上昇・性能");

                        // (selTier) に応じて WeaponTier::RustyPickaxe と WeaponTier::NormalPickaxe と WeaponTier::SturdyPickaxe と WeaponTier::SharpPickaxe と WeaponTier::RelicPickaxe などの処理を振り分ける。
                        switch (selTier)
                        {
                        case WeaponTier::RustyPickaxe:
                            ImGui::BulletText(u8"攻撃力: 10 / 採掘速度: 基準(100%%)");
                            ImGui::TextDisabled(u8"  初期所持の古いピッケル。");
                            break;
                        case WeaponTier::NormalPickaxe:
                            ImGui::BulletText(u8"攻撃力: 15 / 採掘速度: +25%% (125%%)");
                            ImGui::TextDisabled(u8"  一般的な標準ピッケル。");
                            break;
                        case WeaponTier::SturdyPickaxe:
                            ImGui::BulletText(u8"攻撃力: 22 / 採掘速度: +50%% (150%%)");
                            ImGui::TextDisabled(u8"  強固な金属で鍛えられた良質なピッケル。");
                            break;
                        case WeaponTier::SharpPickaxe:
                            ImGui::BulletText(u8"攻撃力: 30 / 採掘速度: +75%% (175%%)");
                            ImGui::TextDisabled(u8"  鋭利な刃先を持ち、硬い鉱床も容易に穿つ。");
                            break;
                        case WeaponTier::RelicPickaxe:
                            ImGui::BulletText(u8"攻撃力: 45 / 採掘速度: +120%% (220%%)");
                            ImGui::TextColored(ImVec4(0.85f, 0.6f, 1.0f, 1.0f),
                                u8"★遺物ピッケル: 驚異的な採掘速度と威力を誇る伝説の逸品。");
                            break;
                        default:
                            break;
                        }

                        ImGui::Spacing();

                        // TextColoredを処理する。
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 購入に必要なコスト");
                        // hasMaterialPlan は has マテリアル Planのフラグ。条件分岐の切り替えに使う。
                        const bool hasMaterialPlan = (weaponArmamentCosts[selIndex] > 0 || weaponMaterialCosts[selIndex] > 0);

                        if (hasMaterialPlan)
                        {
                            ImGui::BulletText(u8"遺物併用（割引価格）:");
                            ImGui::Text(u8"  %d G (武具遺物 %d個 / 武器遺物 %d個)",
                                weaponDiscountPrices[selIndex], weaponArmamentCosts[selIndex], weaponMaterialCosts[selIndex]);
                        }
                        else
                        {
                            ImGui::BulletText(u8"素材不要（金のみで購入可能）");
                        }

                        ImGui::BulletText(u8"金のみで購入: %d G", weaponMoneyPrices[selIndex]);

                        // Spacingを処理する。
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"■ 現在の所有状況");
                        ImGui::BulletText(u8"%s", m_ownedWeapons[selIndex] ? u8"所有済み" : u8"未所有");
                    }

                    ImGui::EndChild();

                    // Tableを終える。
                    ImGui::EndTable();
                }

                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(u8"旧器加工"))
            {
                ImGui::TextUnformatted(u8"自宅に保管した旧器を加工します。");

                for (const auto& entry : NarakuRelics::GameCatalog())
                {
                    using NarakuRelics::Use;

                    if (entry.use == Use::Sell) continue;
                    const auto output = entry.use == Use::Armament ? RelicType::ArmamentUpgrade :
                        entry.use == Use::Armor ? RelicType::ArmorUpgrade : RelicType::MentalRecovery;
                    const auto inputName = NarakuRelics::SavedName(entry);
                    const auto matches = [&](const RelicItem& item) {
                        return !item.broken && item.name == inputName;
                    };
                    const int count = static_cast<int>(std::count_if(m_storedInventory.begin(), m_storedInventory.end(), matches));
                    ImGui::PushID(entry.id);
                    ImGui::Text(u8"%s %d / %d + %dG → %s ×1", entry.name, count,
                        entry.materialCount, entry.fee, GetRelicTypeName(output));
                    ImGui::BeginDisabled(count < entry.materialCount || m_money < entry.fee);

                    if (ImGui::Button(u8"加工する") && count >= entry.materialCount && m_money >= entry.fee)
                    {
                        // セーブ失敗時に素材・所持金・持込設定と採取順を復元する。
                        const auto previousInventory = m_storedInventory;
                        const auto previousLoadout = m_loadoutRelics;
                        const auto previousOrder = m_nextRelicAcquisitionOrder;
                        const auto outputIndex = static_cast<std::size_t>(output);
                        const bool previouslyIdentified = m_identifiedRelics[outputIndex];

                        for (int used = 0; used < entry.materialCount; ++used)
                            m_storedInventory.erase(std::find_if(m_storedInventory.begin(), m_storedInventory.end(), matches));
                        auto product = CreateRelic(output, GetRelicTypeName(output));
                        product.stabilized = true;
                        m_storedInventory.push_back(product);
                        const auto inputType = entry.highGrade ? RelicType::CashHigh : RelicType::CashLow;
                        const auto index = static_cast<std::size_t>(inputType);
                        m_loadoutRelics[index] = std::min(m_loadoutRelics[index], CountStoredRelics(inputType));
                        m_money -= entry.fee;
                        m_identifiedRelics[outputIndex] = true;

                        if (!SaveProgress())
                        {
                            m_storedInventory = previousInventory;
                            m_loadoutRelics = previousLoadout;
                            m_nextRelicAcquisitionOrder = previousOrder;
                            m_identifiedRelics[outputIndex] = previouslyIdentified;
                            m_money += entry.fee;
                            ShowCenterNotification(u8"保存できなかったため加工を取り消しました。");
                        }
                        else
                        {
                            ShowCenterNotification(u8"旧器を加工しました。");
                        }
                    }

                    ImGui::EndDisabled();
                    ImGui::PopID();
                }

                ImGui::EndTabItem();
            }

            // タブ Barを終える。
            ImGui::EndTabBar();
        }
    });
}

// Armory_Purchase_Modalを描画する。
void SceneNaraku::DrawArmoryPurchaseModal()
{
    // armorDiscountPrices は armorDiscountPricesを保持し、処理対象の数や範囲を決めるために使う。
    static const int armorDiscountPrices[][2] = { { 10, 15 }, { 150, 200 }, { 200, 300 }, { 250, 350 }, { 350, 400 }, { 5000, 6000 } };
    // armorMoneyPrices は armor 所持金 Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int armorMoneyPrices[][2] = { { 10, 15 }, { 150, 200 }, { 1000, 1500 }, { 1250, 1750 }, { 1750, 2000 }, { 25000, 30000 } };
    static const int armorArmamentCosts[][2] = { { 0, 0 }, { 0, 0 }, { 3, 4 }, { 4, 6 }, { 7, 10 }, { 17, 19 } };
    // armorMaterialCosts は armor マテリアル Costsを保持し、関連する処理で状態や値を参照するために使う。
    static const int armorMaterialCosts[][2] = { { 0, 0 }, { 0, 0 }, { 5, 7 }, { 7, 9 }, { 5, 7 }, { 15, 19 } };
    // weaponDiscountPrices は weaponDiscountPricesを保持し、処理対象の数や範囲を決めるために使う。
    static const int weaponDiscountPrices[] = { 5, 500, 1250, 1500, 5000 };
    // weaponMoneyPrices は weapon 所持金 Pricesを保持し、関連する処理で状態や値を参照するために使う。
    static const int weaponMoneyPrices[] = { 5, 500, 1250, 1500, 25000 };
    static const int weaponArmamentCosts[] = { 0, 0, 0, 0, 11 };
    // weaponMaterialCosts は weapon マテリアル Costsを保持し、関連する処理で状態や値を参照するために使う。
    static const int weaponMaterialCosts[] = { 0, 0, 0, 0, 21 };

    // 条件 (m_armoryUI.openPurchaseModal) を確認する。
    if (m_armoryUI.openPurchaseModal)
    {
        ImGui::OpenPopup(u8"武具購入##ArmoryPurchasePopupModal");
        m_armoryUI.openPurchaseModal = false;
    }

    // Next ウィンドウ サイズを設定する。
    ImGui::SetNextWindowSize(ImVec2(480.0f, 380.0f), ImGuiCond_Always);

    if (NarakuUi::BeginPopupModal(u8"武具購入##ArmoryPurchasePopupModal", nullptr, ImGuiWindowFlags_NoResize))
    {
        if (m_armoryUI.modalIsWeapon)
        {
            // === 武器の購入 ===
            const std::size_t tierIndex = static_cast<std::size_t>(std::max(0, std::min(m_armoryUI.modalWeaponTier, static_cast<int>(WeaponTier::Unknown) - 1)));
            // tier は tierを保持し、条件を満たすか判定するために使う。
            const WeaponTier tier = static_cast<WeaponTier>(tierIndex);
            // owned は ownedのフラグ。条件分岐の切り替えに使う。
            const bool owned = m_ownedWeapons[tierIndex];

            // TextColoredを処理する。
            ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【武器購入】 %s", GetWeaponName(tier));
            ImGui::Separator();

            // 条件 (owned) を確認する。
            if (owned)
            {
                ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), u8"※この武器はすでに所有しています。");

                if (m_webTerrainTrial && m_equippedWeapon != tier && ImGui::Button(u8"装備する"))
                {
                    m_equippedWeapon = tier;
                    if (m_webCampaign) SaveProgress();
                    ImGui::CloseCurrentPopup();
                }
            }
            else
            {
                // discountPrice は discountPriceを保持し、Text に渡すときに使う。
                const int discountPrice = weaponDiscountPrices[tierIndex];
                // moneyPrice は 所持金 Priceを保持し、Text に渡すときに使う。
                const int moneyPrice = weaponMoneyPrices[tierIndex];
                // reqArmament は reqArmamentを保持し、条件を満たすか判定するために使う。
                const int reqArmament = weaponArmamentCosts[tierIndex];
                // reqWeapon は reqWeaponを保持し、条件を満たすか判定するために使う。
                const int reqWeapon = weaponMaterialCosts[tierIndex];
                // curArmament は CountStoredRelics から取得した curArmament。Text に渡すときに使う。
                const int curArmament = CountStoredRelics(RelicType::ArmamentUpgrade);
                // curWeapon は CountStoredRelics から取得した curWeapon。Text に渡すときに使う。
                const int curWeapon = CountStoredRelics(RelicType::WeaponUpgrade);

                // can Buy マテリアルを用意する。
                // canBuyMaterial は can Buy マテリアルのフラグ。BeginDisabled に渡す判定値として使う。
                const bool canBuyMaterial = (m_money >= discountPrice) && (curArmament >= reqArmament) && (curWeapon >= reqWeapon);
                // canBuyMoney は can Buy 所持金のフラグ。BeginDisabled に渡す判定値として使う。
                const bool canBuyMoney = (m_money >= moneyPrice);

                // --- 遺物を消費して買う ---
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"▼ 遺物を消費して購入（割引）");

                if (reqArmament > 0 || reqWeapon > 0)
                {
                    ImGui::Text(u8"必要金: %d G (所持: %d G)", discountPrice, m_money);
                    ImGui::Text(u8"必要素材: 武具強化 %d個 (所持: %d個) / 武器強化 %d個 (所持: %d個)",
                        reqArmament, curArmament, reqWeapon, curWeapon);
                }
                else
                {
                    ImGui::Text(u8"必要金: %d G (所持: %d G) ※素材不要", discountPrice, m_money);
                }

                // Disabledを開始する。
                ImGui::BeginDisabled(!canBuyMaterial);

                if (ImGui::Button(u8"遺物を消費して買う##BuyWeaponMat", ImVec2(220.0f, 0.0f)))
                {
                    TryBuyWeapon(tier, true);
                    ImGui::CloseCurrentPopup();
                }

                ImGui::EndDisabled();

                // Spacingを処理する。
                ImGui::Spacing();
                ImGui::Separator();

                // --- 金のみを消費して買う ---
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"▼ 金のみを消費して購入");
                ImGui::Text(u8"必要金: %d G (所持: %d G)", moneyPrice, m_money);

                // Disabledを開始する。
                ImGui::BeginDisabled(!canBuyMoney);

                if (ImGui::Button(u8"金のみを消費して買う##BuyWeaponMoney", ImVec2(220.0f, 0.0f)))
                {
                    TryBuyWeapon(tier, false);
                    ImGui::CloseCurrentPopup();
                }

                ImGui::EndDisabled();
            }
        }
        else
        {
            // === 防具の購入 ===
            const std::size_t tierIndex = static_cast<std::size_t>(std::max(0, std::min(m_armoryUI.modalArmorTier, static_cast<int>(ArmorTier::Unknown) - 1)));
            // tier は tierを保持し、条件を満たすか判定するために使う。
            const ArmorTier tier = static_cast<ArmorTier>(tierIndex);

            // TextColoredを処理する。
            ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), u8"【防具購入】 %s", GetArmorName(tier));
            ImGui::TextUnformatted(u8"購入する部位を選択してください:");
            ImGui::RadioButton(u8"頭防具", &m_armoryUI.modalArmorSlot, 0);
            ImGui::SameLine();
            ImGui::RadioButton(u8"胴防具", &m_armoryUI.modalArmorSlot, 1);
            ImGui::Separator();

            // 枠を用意する。
            const int slot = m_armoryUI.modalArmorSlot; // 0: 頭, 1: 胴
            // owned は ownedのフラグ。条件分岐の切り替えに使う。
            const bool owned = (slot == 0) ? m_ownedHeadArmor[tierIndex] : m_ownedBodyArmor[tierIndex];

            // 条件 (owned) を確認する。
            if (owned)
            {
                ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), u8"※選択中の部位（%s）はすでに所有しています。", slot == 0 ? u8"頭" : u8"胴");
                auto& equipped = slot == 0 ? m_equippedHeadArmor : m_equippedBodyArmor;

                if (m_webTerrainTrial && equipped != tier && ImGui::Button(u8"装備する"))
                {
                    const float oldHp = GetMaxHp();
                    const float oldStamina = GetMaxStamina();
                    const float oldMental = GetMaxMental();
                    equipped = tier;
                    PreserveResourceRatios(oldHp, oldStamina, oldMental);
                    if (m_webCampaign) SaveProgress();
                    ImGui::CloseCurrentPopup();
                }
            }
            else
            {
                // discountPrice は discountPriceを保持し、Text に渡すときに使う。
                const int discountPrice = armorDiscountPrices[tierIndex][slot];
                // moneyPrice は 所持金 Priceを保持し、Text に渡すときに使う。
                const int moneyPrice = armorMoneyPrices[tierIndex][slot];
                // reqArmament は reqArmamentを保持し、条件を満たすか判定するために使う。
                const int reqArmament = armorArmamentCosts[tierIndex][slot];
                // reqArmor は reqArmorを保持し、条件を満たすか判定するために使う。
                const int reqArmor = armorMaterialCosts[tierIndex][slot];
                // curArmament は CountStoredRelics から取得した curArmament。Text に渡すときに使う。
                const int curArmament = CountStoredRelics(RelicType::ArmamentUpgrade);
                // curArmor は CountStoredRelics から取得した curArmor。Text に渡すときに使う。
                const int curArmor = CountStoredRelics(RelicType::ArmorUpgrade);

                // can Buy マテリアルを用意する。
                // canBuyMaterial は can Buy マテリアルのフラグ。BeginDisabled に渡す判定値として使う。
                const bool canBuyMaterial = (m_money >= discountPrice) && (curArmament >= reqArmament) && (curArmor >= reqArmor);
                // canBuyMoney は can Buy 所持金のフラグ。BeginDisabled に渡す判定値として使う。
                const bool canBuyMoney = (m_money >= moneyPrice);

                // --- 遺物を消費して買う ---
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"▼ 遺物を消費して購入（割引）");

                if (reqArmament > 0 || reqArmor > 0)
                {
                    ImGui::Text(u8"必要金: %d G (所持: %d G)", discountPrice, m_money);
                    ImGui::Text(u8"必要素材: 武具強化 %d個 (所持: %d個) / 防具強化 %d個 (所持: %d個)",
                        reqArmament, curArmament, reqArmor, curArmor);
                }
                else
                {
                    ImGui::Text(u8"必要金: %d G (所持: %d G) ※素材不要", discountPrice, m_money);
                }

                // Disabledを開始する。
                ImGui::BeginDisabled(!canBuyMaterial);

                if (ImGui::Button(u8"遺物を消費して買う##BuyArmorMat", ImVec2(220.0f, 0.0f)))
                {
                    TryBuyArmor(tier, slot == 0, true);
                    ImGui::CloseCurrentPopup();
                }

                ImGui::EndDisabled();

                // Spacingを処理する。
                ImGui::Spacing();
                ImGui::Separator();

                // --- 金のみを消費して買う ---
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), u8"▼ 金のみを消費して購入");
                ImGui::Text(u8"必要金: %d G (所持: %d G)", moneyPrice, m_money);

                // Disabledを開始する。
                ImGui::BeginDisabled(!canBuyMoney);

                if (ImGui::Button(u8"金のみを消費して買う##BuyArmorMoney", ImVec2(220.0f, 0.0f)))
                {
                    TryBuyArmor(tier, slot == 0, false);
                    ImGui::CloseCurrentPopup();
                }

                ImGui::EndDisabled();
            }
        }

        // Spacingを処理する。
        ImGui::Spacing();
        ImGui::Separator();

        if (NarakuUi::BackButton(u8"閉じる", ImVec2(100.0f, 0.0f)))
        {
            ImGui::CloseCurrentPopup();
        }

        // Popupを終える。
        ImGui::EndPopup();
    }
}

// Restaurantを描画する。
void SceneNaraku::DrawRestaurant()
{
    DrawTownFrame(u8"地上レストラン", [this]()
    {
        ImGui::Text(u8"所持金: %d G", m_money);
        ImGui::Separator();
        // development は GetTownDevelopmentStage から取得した development。後続処理を続けられるか判定するために使う。
        const int development = GetTownDevelopmentStage();
        ImGui::Text(u8"町発展段階: %d", development);

        // kGroundMealsの要素数分を順に処理する。各回で IDを積む。Textを処理する。
        for (const MealDefinition& meal : kGroundMeals)
        {
            if (meal.requiredDevelopment > development) continue;
            ImGui::PushID(static_cast<int>(meal.id));
            ImGui::Text(u8"%s  %dG / HP・精神力・満腹度・水分 %.0f%%回復",
                meal.name, meal.price, meal.recoveryRatio * 100.0f);
            if (meal.durationDays > 0)
            {
                ImGui::SameLine();
                ImGui::TextDisabled(u8"%d日間バフ", meal.durationDays);
            }

            if (ImGui::Button(u8"注文する", ImVec2(180.0f, 0.0f))) TryUseMeal(meal);
            ImGui::PopID();
        }

        ImGui::Separator();
        ImGui::Text(u8"給水所（無料）");

        if (m_hydration < kHydrationMaximum && ImGui::Button(u8"安全な水を直接飲む（水分+25）"))
        {
            DrinkWater(kWaterDrinkAmount, WaterQuality::Safe, 0.0f);
            SaveProgress();
            ShowCenterNotification(u8"安全な水を飲みました。");
        }

        auto& bottles = (m_webTerrainTrial && !m_webCampaign) ? m_waterBottles : m_storedWaterBottles;
        // emptyBottle は find_if から取得した emptyBottle。後続処理を続けられるか判定するために使う。
        const auto emptyBottle = std::find_if(bottles.begin(), bottles.end(),
            [](const WaterBottle& bottle) { return bottle.amount <= 0.0f; });
        if (emptyBottle != bottles.end() && ImGui::Button(u8"空の水筒1本を安全な水で満たす"))
        {
            emptyBottle->amount = kWaterBottleCapacity;
            emptyBottle->quality = WaterQuality::Safe;
            emptyBottle->foodPoisoningChance = 0.0f;
            SaveProgress();
            ShowCenterNotification(u8"水筒を安全な水で満たしました。");
        }
    });
}

// Base_Interaction_Markerを描画する。
void SceneNaraku::DrawBaseInteractionMarker() const
{
    // nearest は nearestを保持し、条件を満たすか判定するために使う。
    const NarakuMap::BasePoint* nearest = nullptr;
    // nearestDistance は nearest 距離を保持し、条件を満たすか判定するために使う。
    float nearestDistance = std::numeric_limits<float>::max();

    // m_runtimeMap.basesの要素数分を順に処理する。各回で nearest 距離を更新する。nearestを更新する。
    for (const NarakuMap::BasePoint& base : m_runtimeMap.bases)
    {
        // layerIndex は レイヤー インデックスを保持し、配列や一覧の参照位置を指定する。
        const int layerIndex = NarakuMap::FindLayerIndexById(m_runtimeMap, base.layerId);

        if (layerIndex < 0 ||
            std::fabs(m_runtimeMap.terrainLayers[static_cast<std::size_t>(layerIndex)].layerDepth - m_player.depth) > 0.35f)
        {
            continue;
        }

        // distance は Distance から取得した 距離。後続処理を続けられるか判定するために使う。
        const float distance = Distance(m_player.pos, { base.xz.x, base.xz.z });

        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = &base;
        }
    }

    if (nearest == nullptr || nearestDistance > 3.5f) return;

    // * viewportを用意する。
    // viewport は GetMainViewport から取得した viewport。ImVec2 に渡すときに使う。
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
        viewport->WorkPos.y + viewport->WorkSize.y - 80.0f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    ImGui::Begin("BaseInteractionPrompt", nullptr, ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Text(u8"%s  %s", nearest->type == NarakuMap::BaseType::SecondBase ? u8"第二拠点" : u8"前衛拠点",
        nearestDistance <= kInteractRange ? u8"[F] 利用" : u8"もう少し近づいてください");
    ImGui::End();
}

// Show 中心 Notificationを処理する。empty->amountを更新する。
void SceneNaraku::FillSafeWater(bool useStoredBottles)
{
    std::vector<WaterBottle>& bottles = useStoredBottles ? m_storedWaterBottles : m_waterBottles;
    // empty は find_if から取得した empty。後続処理を続けられるか判定するために使う。
    const auto empty = std::find_if(bottles.begin(), bottles.end(),
        [](const WaterBottle& bottle) { return bottle.amount <= 0.0f; });
    if (empty == bottles.end())
    {
        ShowCenterNotification(u8"空の水筒がありません。");
        return;
    }

    empty->amount = kWaterBottleCapacity;
    empty->quality = WaterQuality::Safe;
    empty->foodPoisoningChance = 0.0f;
    SaveProgress();
    ShowCenterNotification(u8"水筒を安全な水で満たしました。");
}

// Use_Second_Base_Mealの条件を満たす場合に処理する。
bool SceneNaraku::TryUseSecondBaseMeal()
{
    if (m_money < kSecondBaseMealPrice)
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

    m_money -= kSecondBaseMealPrice;
    m_fullness = kFullnessMaximum;
    m_hydration = std::min(kHydrationMaximum, m_hydration + kFoodHydrationRecovery);
    m_player.hp = std::min(GetMaxHp(), m_player.hp + GetMaxHp() * kRestaurantHpRatio);
    m_player.mental = std::min(GetMaxMental(), m_player.mental + GetMaxMental() * kRestaurantMentalRatio);
    SaveProgress();
    ShowCenterNotification(u8"第二拠点で食事をしました。");
    return true;
}

// Use_Forward_Base_Mealの条件を満たす場合に処理する。
bool SceneNaraku::TryUseForwardBaseMeal()
{
    if (m_money < kForwardBaseMealPrice)
    {
        ShowCenterNotification(u8"所持金が足りません。");
        return false;
    }

    if (m_player.hp >= GetMaxHp() && m_fullness >= kFullnessMaximum)
    {
        ShowCenterNotification(u8"今は食事をする必要がありません。");
        return false;
    }

    m_money -= kForwardBaseMealPrice;
    m_player.hp = std::min(GetMaxHp(), m_player.hp + GetMaxHp() * kForwardBaseMealRecoveryRatio);
    m_fullness = std::min(kFullnessMaximum,
        m_fullness + kFullnessMaximum * kForwardBaseMealRecoveryRatio);
    SaveProgress();
    ShowCenterNotification(u8"前衛拠点で食事をしました。深層では精神までは休まりません。");
    return true;
}

// gameSecondsを更新する。realSecondsを更新する。
void SceneNaraku::AdvanceWorldTime(double gameSeconds, double realSeconds)
{
    gameSeconds = std::max(0.0, gameSeconds);
    realSeconds = std::max(0.0, realSeconds);
    UpdateRespawns(static_cast<float>(realSeconds));
    UpdateMiningRespawns(static_cast<float>(realSeconds));
    UpdateFishingPointRecharge(gameSeconds);
    UpdateMealBuff(static_cast<float>(realSeconds));

    // m_questsの要素数分を順に処理する。各回で quest.cooldownSecondsを更新する。依頼 For 枠を生成する。
    for (std::size_t index = 0; index < m_quests.size(); ++index)
    {
        QuestRecord& quest = m_quests[index];

        if (quest.status == QuestStatus::Available)
        {
            quest.cooldownSeconds -= gameSeconds;

            if (quest.cooldownSeconds <= 0.0) GenerateQuestForSlot(index);
        }
        else if (quest.status == QuestStatus::Active)
        {
            quest.remainingSeconds -= realSeconds;

            if (quest.remainingSeconds <= 0.0) FailQuest(index);
        }
        else if (quest.status == QuestStatus::Cooldown)
        {
            quest.cooldownSeconds -= realSeconds;

            if (quest.cooldownSeconds <= 0.0) GenerateQuestForSlot(index);
        }
    }

    // previousWeekSecondsを用意する。
    // previousWeekSeconds は 直前 Week Secondsを保持し、floor に渡すときに使う。
    const double previousWeekSeconds = m_gameWeekSeconds;
    const std::uint64_t crossedDays = static_cast<std::uint64_t>(
        std::floor((previousWeekSeconds + gameSeconds) / kGameDaySeconds) -
        std::floor(previousWeekSeconds / kGameDaySeconds));
    m_elapsedGameDays += crossedDays;
    m_totalGameDay = static_cast<int>(std::min<std::uint64_t>(9999, m_elapsedGameDays + 1));
    m_gameWeekSeconds += gameSeconds;

    // 条件 (m_gameWeekSeconds >= kGameWeekSeconds) を満たす間繰り返す。各回で m_gameWeekSecondsを更新する。New_Game_Weekを開始する。
    while (m_gameWeekSeconds >= kGameWeekSeconds)
    {
        m_gameWeekSeconds -= kGameWeekSeconds;
        BeginNewGameWeek();
    }
}

// Show 中心 Notificationを処理する。m_moneyを更新する。
void SceneNaraku::StayAtSecondBase()
{
    if (m_money < kSecondBaseLodgingPrice)
    {
        ShowCenterNotification(u8"宿泊料金が足りません。");
        return;
    }

    // current は fmod から取得した 現在。floor に渡すときに使う。
    const double current = std::fmod(std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds);
    // dayStart は day 開始を保持し、関連する処理で状態や値を参照するために使う。
    const double dayStart = std::floor(current / kGameDaySeconds) * kGameDaySeconds;
    const double seven = dayStart + 7.0 * 60.0 * 60.0;
    // target は 対象を保持し、関連する処理で状態や値を参照するために使う。
    const double target = current < seven ? seven : seven + kGameDaySeconds;
    // elapsedGameSeconds は 経過 ゲーム Secondsを保持し、AdvanceWorldTime に渡すときに使う。
    const double elapsedGameSeconds = target - current;
    // elapsedRealSeconds は 経過 Real Secondsを保持し、AdvanceWorldTime に渡すときに使う。
    const double elapsedRealSeconds = elapsedGameSeconds / kGameTimeScale;
    m_money -= kSecondBaseLodgingPrice;
    m_player.mental = std::min(GetMaxMental(), m_player.mental + GetMaxMental() * 0.40f);
    AdvanceWorldTime(elapsedGameSeconds, elapsedRealSeconds);
    SaveProgress();
    ShowCenterNotification(u8"第二拠点に宿泊し、午前7時に起床しました。");
}

// Second_Base_Sale_Multiplierを取得する。
float SceneNaraku::GetSecondBaseSaleMultiplier(const RelicItem& item) const
{
    // day は dayを保持し、配列や一覧の参照位置を指定する。
    const int day = static_cast<int>(std::fmod(std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds) /
        kGameDaySeconds);
    enum class Category { Cash, Upgrade, Special, Broken };
    // category は categoryを保持し、条件を満たすか判定するために使う。
    Category category = Category::Special;

    if (item.broken) category = Category::Broken;
    else if (item.type == RelicType::CashLow || item.type == RelicType::CashHigh) category = Category::Cash;
    else if (item.type == RelicType::ArmamentUpgrade || item.type == RelicType::WeaponUpgrade ||
        item.type == RelicType::ArmorUpgrade) category = Category::Upgrade;

    // high[]を用意する。
    // high は highを保持し、条件を満たすか判定するために使う。
    static constexpr Category high[] = { Category::Upgrade, Category::Special, Category::Upgrade,
        Category::Cash, Category::Cash, Category::Broken, Category::Special };
    // low は lowを保持し、条件を満たすか判定するために使う。
    static constexpr Category low[] = { Category::Broken, Category::Upgrade, Category::Special,
        Category::Upgrade, Category::Broken, Category::Special, Category::Cash };
    if (category == high[day]) return 1.50f;
    if (category == low[day]) return 0.75f;
    return 1.0f;
}

// Second_Base_Sellableに該当するか判定する。
bool SceneNaraku::IsSecondBaseSellable(const RelicItem& item) const
{
    if (!IsRelicSellable(item)) return false;
    if (item.broken) return true;
    return item.type == RelicType::CashLow || item.type == RelicType::CashHigh ||
        item.type == RelicType::ArmamentUpgrade || item.type == RelicType::WeaponUpgrade ||
        item.type == RelicType::ArmorUpgrade || item.type == RelicType::Offensive ||
        item.type == RelicType::Survival || item.type == RelicType::MentalRecovery;
}

// Second Base Sale 値を取得する。
int SceneNaraku::GetSecondBaseSaleValue(const RelicItem& item) const
{
    return static_cast<int>(std::lround(static_cast<double>(item.value) * GetSecondBaseSaleMultiplier(item)));
}

// Second_Baseを描画する。
void SceneNaraku::DrawSecondBase()
{
    DrawTownFrame(u8"第二拠点", [this]()
    {
        ImGui::Text(u8"所持金: %d G", m_money);
        ImGui::Separator();

        if (NarakuUi::BeginTabBar("SecondBaseTabs"))
        {
        if (ImGui::BeginTabItem(u8"食事"))
        {
            // development は GetTownDevelopmentStage から取得した development。後続処理を続けられるか判定するために使う。
            const int development = GetTownDevelopmentStage();

            // kSecondMealsの要素数分を順に処理する。各回で IDを積む。Textを処理する。
            for (const MealDefinition& meal : kSecondMeals)
            {
                if (meal.requiredDevelopment > development) continue;
                ImGui::PushID(static_cast<int>(meal.id));
                ImGui::Text(u8"%s  %dG / %.0f%%回復 / %d日間", meal.name, meal.price,
                    meal.recoveryRatio * 100.0f, meal.durationDays);
                if (ImGui::Button(u8"注文する")) TryUseMeal(meal);
                ImGui::PopID();
            }

            ImGui::Separator();
            ImGui::Text(u8"携帯食料 20G / 個");

            if (ImGui::Button(u8"携帯食料を1個買う") && m_money >= kFoodPrice * 2)
            {
                m_money -= kFoodPrice * 2;
                ++m_foodCount;
                SaveProgress();
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"給水"))
        {
            if (ImGui::Button(u8"安全な水を直接飲む（水分+25）"))
            {
                DrinkWater(kWaterDrinkAmount, WaterQuality::Safe, 0.0f);
                SaveProgress();
            }

            if (ImGui::Button(u8"空の水筒1本を満たす")) FillSafeWater(false);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"宿泊"))
        {
            ImGui::TextWrapped(u8"1,000Gで次の午前7時まで休み、最大精神力の40%%分を回復します。時間依存イベントも進行します。");

            if (ImGui::Button(u8"宿泊する（1,000G）")) StayAtSecondBase();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"売却"))
        {
            // weekdays は weekdaysを保持し、Text に渡すときに使う。
            static const char* weekdays[] = { u8"月", u8"火", u8"水", u8"木", u8"金", u8"土", u8"日" };
            // day は dayを保持し、配列や一覧の参照位置を指定する。
            const int day = static_cast<int>(std::fmod(std::max(0.0, m_gameWeekSeconds), kGameWeekSeconds) / kGameDaySeconds);
            ImGui::Text(u8"%s曜日の相場", weekdays[day]);
            // found は foundのフラグ。条件分岐の切り替えに使う。
            bool found = false;

            // indexがstatic_cast<int>(m_inventory.size())未満の範囲を順に処理する。各回で foundを更新する。IDを積む。
            for (int index = 0; index < static_cast<int>(m_inventory.size()); ++index)
            {
                const RelicItem& item = m_inventory[static_cast<std::size_t>(index)];

                if (!IsSecondBaseSellable(item)) continue;
                found = true;
                ImGui::PushID(index);
                ImGui::Text(u8"%s  %dG（%.2g倍）", GetRelicDisplayName(item),
                    GetSecondBaseSaleValue(item), GetSecondBaseSaleMultiplier(item));
                ImGui::SameLine();

                if (ImGui::SmallButton(u8"売却"))
                {
                    m_money += GetSecondBaseSaleValue(item);
                    m_inventory.erase(m_inventory.begin() + index);
                    SaveProgress();
                    ImGui::PopID();
                    break;
                }

                ImGui::PopID();
            }

            // indexがstatic_cast<int>(m_portableLights.size())未満の範囲を順に処理する。各回で foundを更新する。IDを積む。
            for (int index = 0; index < static_cast<int>(m_portableLights.size()); ++index)
            {
                PortableLight& light = m_portableLights[static_cast<std::size_t>(index)];

                if (!light.broken) continue;
                found = true;
                // multiplier は multiplierを保持し、lround に渡すときに使う。
                const float multiplier = day == 5 ? 1.50f : (day == 0 || day == 4 ? 0.75f : 1.0f);
                // price は priceを保持し、Text に渡すときに使う。
                const int price = static_cast<int>(std::lround(kBrokenPortableLightSellPrice * multiplier));
                ImGui::PushID(10000 + index);
                ImGui::Text(u8"ライト（破損）  %dG（%.2g倍）", price, multiplier);
                ImGui::SameLine();

                if (ImGui::SmallButton(u8"売却"))
                {
                    m_money += price;
                    m_portableLights.erase(m_portableLights.begin() + index);
                    SaveProgress();
                    ImGui::PopID();
                    break;
                }

                ImGui::PopID();
            }

            if (!found) ImGui::TextDisabled(u8"売却できる遺物を所持していません。");
            ImGui::EndTabItem();
        }
            ImGui::EndTabBar();
        }
    }, Mode::Explore, u8"拠点を出る");
}

// Forward_Baseを描画する。
void SceneNaraku::DrawForwardBase()
{
    DrawTownFrame(u8"前衛拠点", [this]()
    {
        ImGui::Text(u8"所持金: %d G", m_money);
        ImGui::Separator();
        // buyCurrent は buy 現在を保持し、関連する処理で状態や値を参照するために使う。
        auto buyCurrent = [this](const char* name, int price, int& count)
        {
        ImGui::Text(u8"%s  %dG", name, price);
        ImGui::SameLine();
        ImGui::PushID(name);
        ImGui::BeginDisabled(m_money < price);

        if (ImGui::SmallButton(u8"購入"))
        {
            m_money -= price;
            ++count;
            SaveProgress();
            ShowCenterNotification(std::string(name) + u8"を購入しました。");
        }

        ImGui::EndDisabled();
        ImGui::PopID();
        };
        // countCarriedRelics は 件数 Carried Relicsを保持し、関連する処理で状態や値を参照するために使う。
        auto countCarriedRelics = [this](RelicType type)
        {
        return static_cast<int>(std::count_if(m_inventory.begin(), m_inventory.end(),
            [type](const RelicItem& item) { return item.type == type; }));
        };
        auto consumeCarriedRelics = [this](RelicType type, int count)
        {
        // 継続条件 it != m_inventory.end() && count > 0 を満たす間繰り返す。各回で itを更新する。
        // it は itを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (auto it = m_inventory.begin(); it != m_inventory.end() && count > 0;)
        {
            if (it->type == type)
            {
                it = m_inventory.erase(it);
                --count;
            }
            else ++it;
        }
        };

        if (NarakuUi::BeginTabBar("ForwardBaseTabs"))
        {
        if (ImGui::BeginTabItem(u8"商店"))
        {
            auto buyRelic = [this](RelicType type, int price)
            {
                // name は GetRelicTypeName から取得した 名前。Text に渡すときに使う。
                const char* name = GetRelicTypeName(type);
                ImGui::Text(u8"%s  %dG", name, price);
                ImGui::SameLine();
                ImGui::PushID(static_cast<int>(type));
                ImGui::BeginDisabled(m_money < price);

                if (ImGui::SmallButton(u8"購入"))
                {
                    m_money -= price;
                    // item は CreateRelic から取得した アイテム。処理に合わせて更新する。
                    RelicItem item = CreateRelic(type, name);
                    item.stabilized = true;
                    m_inventory.push_back(item);
                    m_identifiedRelics[static_cast<std::size_t>(type)] = true;
                    SaveProgress();
                    ShowCenterNotification(std::string(name) + u8"を購入しました。");
                }

                ImGui::EndDisabled();
                ImGui::PopID();
            };
            buyCurrent(u8"携帯食料", kFoodPrice, m_foodCount);
            ImGui::Text(u8"水筒  %dG", kWaterBottlePrice); ImGui::SameLine();

            if (ImGui::SmallButton(u8"購入##forwardBottle") && m_money >= kWaterBottlePrice)
            { m_money -= kWaterBottlePrice; m_waterBottles.push_back({}); SaveProgress(); }
            ImGui::Text(u8"料理セット  %dG", kCookingKitPrice); ImGui::SameLine();

            if (ImGui::SmallButton(u8"購入##forwardKit") && m_money >= kCookingKitPrice)
            { m_money -= kCookingKitPrice; m_cookingKits.push_back({}); SaveProgress(); }
            buyRelic(RelicType::ArmamentUpgrade, 600);
            buyRelic(RelicType::WeaponUpgrade, 700);
            buyRelic(RelicType::ArmorUpgrade, 700);
            ImGui::Separator();
            buyCurrent(u8"行動食1号", kRationOnePrice, m_rationOneCount);
            buyCurrent(u8"カートリッジ", kCartridgePrice, m_cartridgeCount);
            buyCurrent(u8"見たことない魚", kUnknownFishPrice, m_rawFishCount);
            ImGui::TextDisabled(u8"魚: 重量20 / 生食 満腹度+10・精神力+5 / 調理後 満腹度+50・精神力+25");

            if (m_rawFishCount > 0 && ImGui::SmallButton(u8"未調理の魚を売却（500G）"))
            { --m_rawFishCount; m_money += 500; SaveProgress(); }
            if (m_cookedFishCount > 0 && ImGui::SmallButton(u8"調理済みの魚を売却（400G）"))
            { --m_cookedFishCount; m_money += 400; SaveProgress(); }
            // sizeNames は サイズ Namesを保持し、Text に渡すときに使う。
            static const char* sizeNames[] = { u8"小", u8"中", u8"大" };

            // sizeが3未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
            for (int size = 0; size < 3; ++size)
            {
                ImGui::PushID(4200 + size);
                ImGui::Text(u8"魚（%s） 生:%d / 調理済み:%d", sizeNames[size],
                    m_rawSizedFish[static_cast<size_t>(size)], m_cookedSizedFish[static_cast<size_t>(size)]);
                if (m_rawSizedFish[static_cast<size_t>(size)] > 0 && ImGui::SmallButton(u8"生を売却"))
                { --m_rawSizedFish[static_cast<size_t>(size)]; m_money += kRawSizedFishSellValues[static_cast<size_t>(size)]; SaveProgress(); }
                ImGui::SameLine();

                if (m_cookedSizedFish[static_cast<size_t>(size)] > 0 && ImGui::SmallButton(u8"調理済みを売却"))
                { --m_cookedSizedFish[static_cast<size_t>(size)]; m_money += kCookedSizedFishSellValues[static_cast<size_t>(size)]; SaveProgress(); }
                ImGui::PopID();
            }

            ImGui::SeparatorText(u8"遺物売却");
            // hasSellableRelic は hasSellableRelicのフラグ。条件分岐の切り替えに使う。
            bool hasSellableRelic = false;

            // indexがstatic_cast<int>(m_inventory.size())未満の範囲を順に処理する。各回で hasSellableRelicを更新する。IDを積む。
            for (int index = 0; index < static_cast<int>(m_inventory.size()); ++index)
            {
                const RelicItem& item = m_inventory[static_cast<std::size_t>(index)];

                if (!IsRelicSellable(item)) continue;
                hasSellableRelic = true;
                ImGui::PushID(3000 + index);
                ImGui::Text(u8"%s  %dG", GetRelicDisplayName(item), item.value);
                ImGui::SameLine();

                if (ImGui::SmallButton(u8"売却"))
                {
                    m_money += item.value;
                    m_inventory.erase(m_inventory.begin() + index);
                    SaveProgress();
                    ImGui::PopID();
                    break;
                }

                ImGui::PopID();
            }

            if (!hasSellableRelic) ImGui::TextDisabled(u8"売却できる遺物を所持していません。");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"武具屋"))
        {
            // armorDiscountPrices は armorDiscountPricesを保持し、TextDisabled に渡すときに使う。
            static const int armorDiscountPrices[][2] = { {10,15}, {150,200}, {200,300}, {250,350}, {350,400}, {5000,6000} };
            // armorMoneyPrices は armor 所持金 Pricesを保持し、TextDisabled に渡すときに使う。
            static const int armorMoneyPrices[][2] = { {10,15}, {150,200}, {1000,1500}, {1250,1750}, {1750,2000}, {25000,30000} };
            // armorArmamentCosts は armorArmamentCostsを保持し、条件を満たすか判定するために使う。
            static const int armorArmamentCosts[][2] = { {0,0}, {0,0}, {3,4}, {4,6}, {7,10}, {17,19} };
            // armorMaterialCosts は armor マテリアル Costsを保持し、条件を満たすか判定するために使う。
            static const int armorMaterialCosts[][2] = { {0,0}, {0,0}, {5,7}, {7,9}, {5,7}, {15,19} };

            // tierValueがstatic_cast<int>(ArmorTier::Unknown)未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
            for (int tierValue = 0; tierValue < static_cast<int>(ArmorTier::Unknown); ++tierValue)
            {
                // tier は tierを保持し、配列や一覧の参照位置を指定する。
                const ArmorTier tier = static_cast<ArmorTier>(tierValue);
                ImGui::PushID(1000 + tierValue);

                if (!m_ownedHeadArmor[static_cast<std::size_t>(tier)])
                {
                    ImGui::Text(u8"%s 頭", GetArmorName(tier)); ImGui::SameLine();

                    if (ImGui::SmallButton(u8"金のみ##headMoney")) TryBuyArmor(tier, true, false);
                    if (armorArmamentCosts[tierValue][0] > 0 || armorMaterialCosts[tierValue][0] > 0)
                    {
                        ImGui::SameLine();
                        // canBuy は canBuyのフラグ。BeginDisabled に渡す判定値として使う。
                        const bool canBuy = m_money >= armorDiscountPrices[tierValue][0] &&
                            countCarriedRelics(RelicType::ArmamentUpgrade) >= armorArmamentCosts[tierValue][0] &&
                            countCarriedRelics(RelicType::ArmorUpgrade) >= armorMaterialCosts[tierValue][0];
                        ImGui::BeginDisabled(!canBuy);

                        if (ImGui::SmallButton(u8"素材併用##headMaterial"))
                        {
                            m_money -= armorDiscountPrices[tierValue][0];
                            consumeCarriedRelics(RelicType::ArmamentUpgrade, armorArmamentCosts[tierValue][0]);
                            consumeCarriedRelics(RelicType::ArmorUpgrade, armorMaterialCosts[tierValue][0]);
                            m_ownedHeadArmor[static_cast<std::size_t>(tier)] = true;
                            SaveProgress();
                        }

                        ImGui::EndDisabled();
                    }

                    ImGui::TextDisabled(u8"  金のみ %dG / 素材併用 %dG（武具%d・装備%d）",
                        armorMoneyPrices[tierValue][0], armorDiscountPrices[tierValue][0],
                        armorArmamentCosts[tierValue][0], armorMaterialCosts[tierValue][0]);
                }

                if (!m_ownedBodyArmor[static_cast<std::size_t>(tier)])
                {
                    ImGui::Text(u8"%s 胴", GetArmorName(tier)); ImGui::SameLine();

                    if (ImGui::SmallButton(u8"金のみ##bodyMoney")) TryBuyArmor(tier, false, false);
                    if (armorArmamentCosts[tierValue][1] > 0 || armorMaterialCosts[tierValue][1] > 0)
                    {
                        ImGui::SameLine();
                        // canBuy は canBuyのフラグ。BeginDisabled に渡す判定値として使う。
                        const bool canBuy = m_money >= armorDiscountPrices[tierValue][1] &&
                            countCarriedRelics(RelicType::ArmamentUpgrade) >= armorArmamentCosts[tierValue][1] &&
                            countCarriedRelics(RelicType::ArmorUpgrade) >= armorMaterialCosts[tierValue][1];
                        ImGui::BeginDisabled(!canBuy);

                        if (ImGui::SmallButton(u8"素材併用##bodyMaterial"))
                        {
                            m_money -= armorDiscountPrices[tierValue][1];
                            consumeCarriedRelics(RelicType::ArmamentUpgrade, armorArmamentCosts[tierValue][1]);
                            consumeCarriedRelics(RelicType::ArmorUpgrade, armorMaterialCosts[tierValue][1]);
                            m_ownedBodyArmor[static_cast<std::size_t>(tier)] = true;
                            SaveProgress();
                        }

                        ImGui::EndDisabled();
                    }

                    ImGui::TextDisabled(u8"  金のみ %dG / 素材併用 %dG（武具%d・装備%d）",
                        armorMoneyPrices[tierValue][1], armorDiscountPrices[tierValue][1],
                        armorArmamentCosts[tierValue][1], armorMaterialCosts[tierValue][1]);
                }

                ImGui::PopID();
            }

            // weaponDiscountPrices は weaponDiscountPricesを保持し、TextDisabled に渡すときに使う。
            static const int weaponDiscountPrices[] = { 5,500,1250,1500,5000 };
            // weaponMoneyPrices は weapon 所持金 Pricesを保持し、TextDisabled に渡すときに使う。
            static const int weaponMoneyPrices[] = { 5,500,1250,1500,25000 };
            // weaponArmamentCosts は weaponArmamentCostsを保持し、条件を満たすか判定するために使う。
            static const int weaponArmamentCosts[] = { 0,0,0,0,11 };
            // weaponMaterialCosts は weapon マテリアル Costsを保持し、条件を満たすか判定するために使う。
            static const int weaponMaterialCosts[] = { 0,0,0,0,21 };

            // tierValueがstatic_cast<int>(WeaponTier::Unknown)未満の範囲を順に処理する。各回で IDを積む。Textを処理する。
            for (int tierValue = 0; tierValue < static_cast<int>(WeaponTier::Unknown); ++tierValue)
            {
                // tier は tierを保持し、配列や一覧の参照位置を指定する。
                const WeaponTier tier = static_cast<WeaponTier>(tierValue);

                if (m_ownedWeapons[static_cast<std::size_t>(tier)]) continue;
                ImGui::PushID(2000 + tierValue);
                ImGui::Text(u8"%s", GetWeaponName(tier)); ImGui::SameLine();

                if (ImGui::SmallButton(u8"金のみ##weaponMoney")) TryBuyWeapon(tier, false);
                if (weaponArmamentCosts[tierValue] > 0 || weaponMaterialCosts[tierValue] > 0)
                {
                    ImGui::SameLine();
                    // canBuy は canBuyのフラグ。BeginDisabled に渡す判定値として使う。
                    const bool canBuy = m_money >= weaponDiscountPrices[tierValue] &&
                        countCarriedRelics(RelicType::ArmamentUpgrade) >= weaponArmamentCosts[tierValue] &&
                        countCarriedRelics(RelicType::WeaponUpgrade) >= weaponMaterialCosts[tierValue];
                    ImGui::BeginDisabled(!canBuy);

                    if (ImGui::SmallButton(u8"素材併用##weaponMaterial"))
                    {
                        m_money -= weaponDiscountPrices[tierValue];
                        consumeCarriedRelics(RelicType::ArmamentUpgrade, weaponArmamentCosts[tierValue]);
                        consumeCarriedRelics(RelicType::WeaponUpgrade, weaponMaterialCosts[tierValue]);
                        m_ownedWeapons[static_cast<std::size_t>(tier)] = true;
                        SaveProgress();
                    }

                    ImGui::EndDisabled();
                }

                ImGui::TextDisabled(u8"  金のみ %dG / 素材併用 %dG（武具%d・武器%d）",
                    weaponMoneyPrices[tierValue], weaponDiscountPrices[tierValue],
                    weaponArmamentCosts[tierValue], weaponMaterialCosts[tierValue]);
                ImGui::PopID();
            }

            ImGui::Separator();

            if (!m_ownedHeadArmor[static_cast<std::size_t>(ArmorTier::Unknown)])
            { ImGui::Text(u8"未知の装備-頭- %dG", kUnknownHeadPrice); ImGui::SameLine(); if (ImGui::SmallButton(u8"購入##unknownHead") && m_money >= kUnknownHeadPrice) { m_money -= kUnknownHeadPrice; m_ownedHeadArmor[static_cast<std::size_t>(ArmorTier::Unknown)] = true; SaveProgress(); } }
            if (!m_ownedBodyArmor[static_cast<std::size_t>(ArmorTier::Unknown)])
            { ImGui::Text(u8"未知の装備-胴- %dG", kUnknownBodyPrice); ImGui::SameLine(); if (ImGui::SmallButton(u8"購入##unknownBody") && m_money >= kUnknownBodyPrice) { m_money -= kUnknownBodyPrice; m_ownedBodyArmor[static_cast<std::size_t>(ArmorTier::Unknown)] = true; SaveProgress(); } }
            if (!m_ownedWeapons[static_cast<std::size_t>(WeaponTier::Unknown)])
            { ImGui::Text(u8"未知の武器 %dG", kUnknownWeaponPrice); ImGui::SameLine(); if (ImGui::SmallButton(u8"購入##unknownWeapon") && m_money >= kUnknownWeaponPrice) { m_money -= kUnknownWeaponPrice; m_ownedWeapons[static_cast<std::size_t>(WeaponTier::Unknown)] = true; SaveProgress(); } }
            ImGui::TextWrapped(u8"未知の装備は頭と胴を揃えて装備した時だけ効果を発揮します。装備変更は自宅で行います。");
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem(u8"レストラン"))
        {
            // development は GetTownDevelopmentStage から取得した development。後続処理を続けられるか判定するために使う。
            const int development = GetTownDevelopmentStage();

            // kForwardMealsの要素数分を順に処理する。各回で IDを積む。Textを処理する。
            for (const MealDefinition& meal : kForwardMeals)
            {
                if (meal.requiredDevelopment > development) continue;
                ImGui::PushID(static_cast<int>(meal.id));
                ImGui::Text(u8"%s  %dG / %.0f%%回復 / %d日間", meal.name, meal.price,
                    meal.recoveryRatio * 100.0f, meal.durationDays);
                if (ImGui::Button(u8"注文する")) TryUseMeal(meal);
                ImGui::PopID();
            }

            ImGui::Separator();

            if (ImGui::Button(u8"安全な水を直接飲む（水分+25）"))
            { DrinkWater(kWaterDrinkAmount, WaterQuality::Safe, 0.0f); SaveProgress(); }
            if (ImGui::Button(u8"空の水筒1本を満たす")) FillSafeWater(false);
            ImGui::EndTabItem();
        }
            ImGui::EndTabBar();
        }
    }, Mode::Explore, u8"拠点を出る");
}

// Abyss_Entranceを描画する。
void SceneNaraku::DrawAbyssEntrance()
{
    ImGui::SetNextWindowPos(ImVec2(400.0f, 170.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(560.0f, 430.0f), ImGuiCond_Always);
    NarakuUi::Begin(u8"奈落塔出入口", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::Text(u8"階級: %s  所持金: %dG", GetRankName(m_adventurerRank), m_money);
    DrawCurrentStatus();
    ImGui::Separator();
    ImGui::TextWrapped(u8"潜行準備は自宅でのみ変更できます。通常潜行、または解放済みの直通門を選択してください。");

    if (ImGui::Button(u8"通常潜行：第一層 上層", ImVec2(260.0f, 0.0f))) StartDive(1);

    // secondFeeを用意する。
    // secondFee は secondFeeを保持し、Text に渡すときに使う。
    const int secondFee = 500 + 250 * m_directGateWeeklyUses[0];
    ImGui::BeginDisabled(static_cast<int>(m_adventurerRank) < static_cast<int>(AdventurerRank::Purple));

    if (ImGui::Button(u8"第二層 上層へ直通", ImVec2(260.0f, 0.0f))) StartDive(2);
    ImGui::SameLine(); ImGui::Text(u8"%dG（今週%d回利用）", secondFee, m_directGateWeeklyUses[0]);
    ImGui::EndDisabled();

    if (static_cast<int>(m_adventurerRank) < static_cast<int>(AdventurerRank::Purple))
        ImGui::TextDisabled(u8"紫印以上で解放");

    // thirdFeeを用意する。
    // thirdFee は thirdFeeを保持し、Text に渡すときに使う。
    const int thirdFee = 2000 + 250 * m_directGateWeeklyUses[1];
    ImGui::BeginDisabled(static_cast<int>(m_adventurerRank) < static_cast<int>(AdventurerRank::Black));

    if (ImGui::Button(u8"第三層 上層へ直通", ImVec2(260.0f, 0.0f))) StartDive(3);
    ImGui::SameLine(); ImGui::Text(u8"%dG（今週%d回利用）", thirdFee, m_directGateWeeklyUses[1]);
    ImGui::EndDisabled();

    if (static_cast<int>(m_adventurerRank) < static_cast<int>(AdventurerRank::Black))
        ImGui::TextDisabled(u8"黒印以上で解放");

    // Separatorを処理する。
    ImGui::Separator();

    if (NarakuUi::BackButton(u8"地上へ戻る", ImVec2(140.0f, 0.0f))) m_mode = Mode::Surface;
    ImGui::End();
}

// 地表 Facility Markersを描画する。
void SceneNaraku::DrawSurfaceFacilityMarkers()
{
    // facility は min_element から取得した facility。後続処理を続けられるか判定するために使う。
    const auto facility = std::min_element(m_surfaceFacilities.begin(), m_surfaceFacilities.end(),
        [this](const SurfaceFacilityState& lhs, const SurfaceFacilityState& rhs)
        { return Distance(lhs.interactionPoint, m_player.pos) < Distance(rhs.interactionPoint, m_player.pos); });
    if (facility == m_surfaceFacilities.end() || Distance(facility->interactionPoint, m_player.pos) > 3.5f) return;
    // name は 名前を保持し、Text に渡すときに使う。
    const char* name = u8"施設";

    if (facility->type == NarakuPiece::SurfaceFacilityType::Home) name = u8"自宅";
    else if (facility->type == NarakuPiece::SurfaceFacilityType::Shop) name = u8"商店";
    else if (facility->type == NarakuPiece::SurfaceFacilityType::Armory) name = u8"武具屋";
    else if (facility->type == NarakuPiece::SurfaceFacilityType::RestaurantQuestDesk) name = u8"レストラン・受注受付";
    else if (facility->type == NarakuPiece::SurfaceFacilityType::AbyssEntrance) name = u8"奈落塔出入口";
    ImGui::SetNextWindowPos(ImVec2(500.0f, 620.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.78f);
    ImGui::Begin(u8"地上施設案内", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Text(u8"[F] %sを利用", name);
    ImGui::End();
}
