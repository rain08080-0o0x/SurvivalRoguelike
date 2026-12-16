/**
 * @file SceneNaraku.Persistence.cpp
 * @brief デバッグ設定、進行状態の初期化、保存、および読込を実装します。
 *
 * SceneNarakuImplementation.h の内部定数と乱数状態を共有して実装します。
 */

#include "SceneNarakuImplementation.h"

using namespace SceneNarakuImplementation;

// Saved 進行状況が存在するか判定する。
bool SceneNaraku::HasSavedProgress(bool webCampaign)
{
    // attributes は GetFileAttributesW から取得した attributes。処理結果として呼び出し元に返す。
    const DWORD attributes = GetFileAttributesW(webCampaign ? kWebProgressPath : kProgressPath);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// New 進行状況を作成する。
bool SceneNaraku::CreateNewProgress()
{
    _wmkdir(kProgressDirectory);
    // staging は stagingを保持し、条件を満たすか判定するために使う。
    const std::wstring staging = std::wstring(kProgressDirectory) + L"/.title-reset-" +
        std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(staging.c_str(), nullptr)) return false;

    // oldPathsを用意する。
    // oldPaths は oldPathsを保持し、条件を満たすか判定するために使う。
    const std::array<const wchar_t*, 2> oldPaths = {
        kWeeklyWorldDirectory, L"Assets/Save/naraku_proto_save.dat" };
    // backups は backupsを保持し、条件を満たすか判定するために使う。
    const std::array<std::wstring, 2> backups = {
        staging + L"/WeeklyWorld", staging + L"/naraku_proto_save.dat" };
    // moved は movedを保持し、条件を満たすか判定するために使う。
    std::array<bool, 2> moved = {};

    // restoreを用意する。
    const auto restore = [&]()
    {
        // oldPathsの要素数分を順に処理する。各回で ファイル Wを移動する。
        for (std::size_t i = 0; i < oldPaths.size(); ++i)
        {
            if (moved[i]) MoveFileW(backups[i].c_str(), oldPaths[i]);
        }

        RemoveDirectoryW(staging.c_str());
    };

    // oldPathsの要素数分を順に処理する。各回で moved[i]を更新する。restoreを処理する。
    for (std::size_t i = 0; i < oldPaths.size(); ++i)
    {
        if (MoveFileW(oldPaths[i], backups[i].c_str()))
            moved[i] = true;
        else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
        {
            restore();
            return false;
        }
    }

    // SaveProgress atomically replaces the main save only after the new data is written.
    if (!SaveProgress())
    {
        DeleteFileW(kWeeklyWorldTempPath);
        DeleteFileW(kWeeklyWorldPath);
        RemoveDirectoryW(kWeeklyWorldDirectory);
        restore();
        return false;
    }

    DeleteFileW(backups[1].c_str());
    // attributes は GetFileAttributesW から取得した attributes。後続処理を続けられるか判定するために使う。
    const DWORD attributes = GetFileAttributesW(backups[0].c_str());

    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
    {
        // pattern は patternを保持し、FindFirstFileW に渡すときに使う。
        const std::wstring pattern = backups[0] + L"/area_*.json";
        // file は ファイルを保持し、条件を満たすか判定するために使う。
        WIN32_FIND_DATAW file = {};
        // search は FindFirstFileW から取得した search。後続処理を続けられるか判定するために使う。
        HANDLE search = FindFirstFileW(pattern.c_str(), &file);

        if (search != INVALID_HANDLE_VALUE)
        {
            // 条件 (FindNextFileW(search, &file)) を満たす間繰り返す。各回で ファイル Wを削除する。
            do
            {
                if ((file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
                    DeleteFileW((backups[0] + L"/" + file.cFileName).c_str());
            } while (FindNextFileW(search, &file));
            FindClose(search);
        }

        DeleteFileW((backups[0] + L"/world.dat").c_str());
        DeleteFileW((backups[0] + L"/world.tmp").c_str());
        RemoveDirectoryW(backups[0].c_str());
    }

    RemoveDirectoryW(staging.c_str());
    m_progressReady = true;
    return true;
}

// デバッグ プレイヤー Paramsを初期状態に戻す。
void SceneNaraku::ResetDebugPlayerParams()
{
    // 既存実装で使っていた固定値を、そのまま初期値として再設定します。
    m_debugPlayerParams.walkSpeed = 1.5f;
    m_debugPlayerParams.runSpeed = 2.5f;
    m_debugPlayerParams.ropeSpeed = 1.0f;
    m_debugPlayerParams.attackPower = kPlayerBaseAttack;
    m_debugPlayerParams.runCostPerSecond = 1.5f;
    m_debugPlayerParams.ropeCostPerSecond = 3.0f;
    m_debugPlayerParams.attackCost = 10.0f;
    m_debugPlayerParams.attackStartup = kAttackStartup;
    m_debugPlayerParams.attackActive = kAttackActive;
    m_debugPlayerParams.attackRecovery = kAttackRecovery;
    m_debugPlayerParams.attackRange = kAttackRange;
    m_debugPlayerParams.attackHalfAngleDegrees = 30.0f;
    m_debugPlayerParams.attackSwingAngleDegrees = 75.0f;
    m_debugPlayerParams.showCharacterCollision = 1.0f;
    m_debugPlayerParams.showAttackCollision = 1.0f;
    m_debugPlayerParams.characterCollisionColor = { 0.55f, 1.0f, 0.10f, 1.0f };
    m_debugPlayerParams.attackCollisionColor = { 1.0f, 0.05f, 0.05f, 1.0f };
    m_debugPlayerParams.miningCost = 7.0f;
    m_debugPlayerParams.stepCost = 5.0f;
    m_debugPlayerParams.jumpCost = 5.0f;
    m_debugPlayerParams.staminaRecoverPerSecond = 2.0f;
    m_debugPlayerParams.upperLayerAlpha = 0.06f;
    m_cameraDistance = kCameraDefaultDistance;
    m_cameraMinPitchDegrees = kCameraDefaultMinPitchDegrees;
    m_cameraMaxPitchDegrees = kCameraDefaultMaxPitchDegrees;
    NormalizeCameraSettings();
}
// デバッグ プレイヤー Paramsを読み込む。
bool SceneNaraku::LoadDebugPlayerParams()
{
    std::ifstream stream(kPlaytestConfigPath, std::ios::binary);

    if (!stream)
    {
        return false;
    }

    // buffer は バッファを保持し、関連する処理で状態や値を参照するために使う。
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    // json は str から取得した json。TryReadJsonFloat に渡すときに使う。
    const std::string json = buffer.str();

    // Read_Json_Floatの条件を満たす場合に処理する。
    TryReadJsonFloat(json, "walkSpeed", m_debugPlayerParams.walkSpeed);
    TryReadJsonFloat(json, "runSpeed", m_debugPlayerParams.runSpeed);
    TryReadJsonFloat(json, "ropeSpeed", m_debugPlayerParams.ropeSpeed);
    m_debugPlayerParams.attackPower = kPlayerBaseAttack;
    TryReadJsonFloat(json, "runCostPerSecond", m_debugPlayerParams.runCostPerSecond);
    TryReadJsonFloat(json, "ropeCostPerSecond", m_debugPlayerParams.ropeCostPerSecond);
    TryReadJsonFloat(json, "attackCost", m_debugPlayerParams.attackCost);
    TryReadJsonFloat(json, "attackStartup", m_debugPlayerParams.attackStartup);
    TryReadJsonFloat(json, "attackActive", m_debugPlayerParams.attackActive);
    TryReadJsonFloat(json, "attackRecovery", m_debugPlayerParams.attackRecovery);
    TryReadJsonFloat(json, "attackRange", m_debugPlayerParams.attackRange);
    TryReadJsonFloat(json, "attackHalfAngleDegrees", m_debugPlayerParams.attackHalfAngleDegrees);
    TryReadJsonFloat(json, "attackSwingAngleDegrees", m_debugPlayerParams.attackSwingAngleDegrees);
    TryReadJsonFloat(json, "showCharacterCollision", m_debugPlayerParams.showCharacterCollision);
    TryReadJsonFloat(json, "showAttackCollision", m_debugPlayerParams.showAttackCollision);
    TryReadJsonFloat(json, "characterCollisionColorR", m_debugPlayerParams.characterCollisionColor.x);
    TryReadJsonFloat(json, "characterCollisionColorG", m_debugPlayerParams.characterCollisionColor.y);
    TryReadJsonFloat(json, "characterCollisionColorB", m_debugPlayerParams.characterCollisionColor.z);
    TryReadJsonFloat(json, "characterCollisionColorA", m_debugPlayerParams.characterCollisionColor.w);
    TryReadJsonFloat(json, "attackCollisionColorR", m_debugPlayerParams.attackCollisionColor.x);
    TryReadJsonFloat(json, "attackCollisionColorG", m_debugPlayerParams.attackCollisionColor.y);
    TryReadJsonFloat(json, "attackCollisionColorB", m_debugPlayerParams.attackCollisionColor.z);
    TryReadJsonFloat(json, "attackCollisionColorA", m_debugPlayerParams.attackCollisionColor.w);
    TryReadJsonFloat(json, "miningCost", m_debugPlayerParams.miningCost);
    TryReadJsonFloat(json, "stepCost", m_debugPlayerParams.stepCost);
    TryReadJsonFloat(json, "jumpCost", m_debugPlayerParams.jumpCost);
    TryReadJsonFloat(json, "staminaRecoverPerSecond", m_debugPlayerParams.staminaRecoverPerSecond);
    TryReadJsonFloat(json, "upperLayerAlpha", m_debugPlayerParams.upperLayerAlpha);
    TryReadJsonFloat(json, "minimapPosX", m_debugPlayerParams.minimapPosX);
    TryReadJsonFloat(json, "minimapPosY", m_debugPlayerParams.minimapPosY);
    TryReadJsonFloat(json, "minimapSize", m_debugPlayerParams.minimapSize);
    TryReadJsonFloat(json, "showMinimap", m_debugPlayerParams.showMinimap);
    TryReadJsonFloat(json, "cameraDistance", m_cameraDistance);
    TryReadJsonFloat(json, "cameraMinPitchDegrees", m_cameraMinPitchDegrees);
    TryReadJsonFloat(json, "cameraMaxPitchDegrees", m_cameraMaxPitchDegrees);
    ClampDebugPlayerParams();
    NormalizeCameraSettings();
    return true;
}

// デバッグ プレイヤー Paramsを保存する。
bool SceneNaraku::SaveDebugPlayerParams() const
{
    // stream は streamを保持し、処理結果として呼び出し元へ返す。
    std::ofstream stream(kPlaytestConfigPath, std::ios::binary | std::ios::trunc);

    if (!stream)
    {
        return false;
    }

    stream << "{\n"
        << "  \"walkSpeed\": " << m_debugPlayerParams.walkSpeed << ",\n"
        << "  \"runSpeed\": " << m_debugPlayerParams.runSpeed << ",\n"
        << "  \"ropeSpeed\": " << m_debugPlayerParams.ropeSpeed << ",\n"
        << "  \"attackPower\": " << m_debugPlayerParams.attackPower << ",\n"
        << "  \"runCostPerSecond\": " << m_debugPlayerParams.runCostPerSecond << ",\n"
        << "  \"ropeCostPerSecond\": " << m_debugPlayerParams.ropeCostPerSecond << ",\n"
        << "  \"attackCost\": " << m_debugPlayerParams.attackCost << ",\n"
        << "  \"attackStartup\": " << m_debugPlayerParams.attackStartup << ",\n"
        << "  \"attackActive\": " << m_debugPlayerParams.attackActive << ",\n"
        << "  \"attackRecovery\": " << m_debugPlayerParams.attackRecovery << ",\n"
        << "  \"attackRange\": " << m_debugPlayerParams.attackRange << ",\n"
        << "  \"attackHalfAngleDegrees\": " << m_debugPlayerParams.attackHalfAngleDegrees << ",\n"
        << "  \"attackSwingAngleDegrees\": " << m_debugPlayerParams.attackSwingAngleDegrees << ",\n"
        << "  \"showCharacterCollision\": " << m_debugPlayerParams.showCharacterCollision << ",\n"
        << "  \"showAttackCollision\": " << m_debugPlayerParams.showAttackCollision << ",\n"
        << "  \"characterCollisionColorR\": " << m_debugPlayerParams.characterCollisionColor.x << ",\n"
        << "  \"characterCollisionColorG\": " << m_debugPlayerParams.characterCollisionColor.y << ",\n"
        << "  \"characterCollisionColorB\": " << m_debugPlayerParams.characterCollisionColor.z << ",\n"
        << "  \"characterCollisionColorA\": " << m_debugPlayerParams.characterCollisionColor.w << ",\n"
        << "  \"attackCollisionColorR\": " << m_debugPlayerParams.attackCollisionColor.x << ",\n"
        << "  \"attackCollisionColorG\": " << m_debugPlayerParams.attackCollisionColor.y << ",\n"
        << "  \"attackCollisionColorB\": " << m_debugPlayerParams.attackCollisionColor.z << ",\n"
        << "  \"attackCollisionColorA\": " << m_debugPlayerParams.attackCollisionColor.w << ",\n"
        << "  \"miningCost\": " << m_debugPlayerParams.miningCost << ",\n"
        << "  \"stepCost\": " << m_debugPlayerParams.stepCost << ",\n"
        << "  \"jumpCost\": " << m_debugPlayerParams.jumpCost << ",\n"
        << "  \"staminaRecoverPerSecond\": " << m_debugPlayerParams.staminaRecoverPerSecond << ",\n"
        << "  \"upperLayerAlpha\": " << m_debugPlayerParams.upperLayerAlpha << ",\n"
        << "  \"minimapPosX\": " << m_debugPlayerParams.minimapPosX << ",\n"
        << "  \"minimapPosY\": " << m_debugPlayerParams.minimapPosY << ",\n"
        << "  \"minimapSize\": " << m_debugPlayerParams.minimapSize << ",\n"
        << "  \"showMinimap\": " << m_debugPlayerParams.showMinimap << ",\n"
        << "  \"cameraDistance\": " << m_cameraDistance << ",\n"
        << "  \"cameraMinPitchDegrees\": " << m_cameraMinPitchDegrees << ",\n"
        << "  \"cameraMaxPitchDegrees\": " << m_cameraMaxPitchDegrees << "\n"
        << "}\n";
    return stream.good();
}

// New 進行状況を初期化する。
void SceneNaraku::InitializeNewProgress()
{
    m_money = 0;
    m_level = 1;
    m_currentExp = 0;
    m_levelProtection = 0;
    m_level100OverflowExp = 0;
    m_fullness = 75.0f;
    m_hydration = 70.0f;
    m_dehydrationZeroTimer = 0.0f;
    m_dehydrationVisionStrength = 0.0f;
    m_hydrationWasZero = false;
    m_storedFoodCount = 0;
    m_loadoutFoodCount = 0;
    m_storedHeatedFoodCount = 0;
    m_loadoutHeatedFoodCount = 0;
    m_storedRationOneCount = 0;
    m_loadoutRationOneCount = 0;
    m_storedRawFishCount = 0;
    m_loadoutRawFishCount = 0;
    m_storedCookedFishCount = 0;
    m_loadoutCookedFishCount = 0;
    m_storedRawSizedFish.fill(0);
    m_loadoutRawSizedFish.fill(0);
    m_storedCookedSizedFish.fill(0);
    m_loadoutCookedSizedFish.fill(0);
    m_storedCartridgeCount = 0;
    m_loadoutCartridgeCount = 0;
    m_rationFullnessWardTimer = 0.0f;
    m_rationHydrationPenaltyTimer = 0.0f;
    m_unknownWeaponChargeTimer = 0.0f;
    m_unknownWeaponCooldownTimer = 0.0f;
    m_unknownWeaponFiredThisHold = false;
    m_activeMeal = MealId::None;
    m_mealBuffRemainingSeconds = 0.0f;
    m_elapsedGameDays = 0;
    m_totalGameDay = 1;
    m_storedWaterBottles.clear();
    m_storedCookingKits.clear();
    m_portableLights.clear();
    m_storedPortableLights.clear();
    m_portableLightOn = false;
    m_storedInventory.clear();
    m_loadoutRelics.fill(0);
    m_identifiedRelics.fill(false);
    m_ownedHeadArmor.fill(false);
    m_ownedBodyArmor.fill(false);
    m_ownedWeapons.fill(false);
    m_ownedHeadArmor[static_cast<std::size_t>(ArmorTier::Leather)] = true;
    m_ownedBodyArmor[static_cast<std::size_t>(ArmorTier::Leather)] = true;
    m_ownedWeapons[static_cast<std::size_t>(WeaponTier::RustyPickaxe)] = true;
    m_equippedHeadArmor = ArmorTier::Leather;
    m_equippedBodyArmor = ArmorTier::Leather;
    m_equippedWeapon = WeaponTier::RustyPickaxe;
    m_itemCountsById.clear();
    m_ownedEquipmentIds = {"armor.leather.head", "armor.leather.body", "weapon.pickaxe.rusty"};
    m_equippedHeadId = "armor.leather.head";
    m_equippedBodyId = "armor.leather.body";
    m_equippedWeaponId = "weapon.pickaxe.rusty";
    m_nextRelicAcquisitionOrder = 1;
    m_uniqueRelicReturned = false;
    m_firstReturnComplete = false;
    m_uniqueRelicCodexUnlocked = false;
    m_uniqueRelicAchievementUnlocked = false;
    m_uniqueRelicStoryUnlocked = false;
    m_adventurerRank = AdventurerRank::Red;
    m_maxReachedDepth = 1;
    m_questDebt = 0;
    m_deathRecoveryPending = false;
    m_deathRecoveryDiscardConfirm = false;
    m_deathRecoveryDepth = 0;
    m_deathRecoveryFee = 0;
    m_pendingDeathRecoveryRelics.clear();
    m_pendingDeathRecoveryFood = 0;
    m_pendingDeathRecoveryHeatedFood = 0;
    m_pendingDeathRecoveryRationOne = 0;
    m_pendingDeathRecoveryRawFish = 0;
    m_pendingDeathRecoveryCookedFish = 0;
    m_pendingDeathRecoveryRawSizedFish.fill(0);
    m_pendingDeathRecoveryCookedSizedFish.fill(0);
    m_pendingDeathRecoveryCartridges = 0;
    m_pendingDeathRecoveryBottles.clear();
    m_pendingDeathRecoveryCookingKits.clear();
    m_pendingDeathReason.clear();
    m_pendingDeathLevelBefore = 1;
    m_pendingDeathLevelAfter = 1;
    m_pendingDeathProtectionConsumed = 0;
    m_gameWeekSeconds = 0.0;
    m_weekSeed = (static_cast<std::uint64_t>(std::random_device{}()) << 32) ^ std::random_device{}();

    if (m_weekSeed == 0) m_weekSeed = 1;
    m_diveWorldSeed = m_weekSeed;
    m_weekResetPending = false;
    m_weeklyAreas.clear();
    m_surfacePins.clear();
    m_directGateWeeklyUses.fill(0);
    m_directGateTargetAreas.fill(-1);
    m_directGateTargetPositions.fill({});
    m_nextQuestId = 1;
    m_quests.clear();
    m_selectedQuest = 0;
    InitializeImportantQuests();
    InitializePromotionQuests();
    m_loadedMapVersion = ReadCurrentMapVersion();
}

// 進行状況を保存する。
bool SceneNaraku::SaveProgress()
{
    if (m_hookTrial || (m_webTerrainTrial && !m_webCampaign) || m_webDiveActive) return true;
#if defined(NARAKU_EDITOR_BUILD)
    return true;
#endif
    if (!m_webCampaign) CaptureWeeklyWorld();
    // directory は directoryを保持し、_wmkdir に渡すときに使う。
    const std::wstring directory = kProgressDirectory;
    // temporaryPath は temporary パスを保持し、処理結果として呼び出し元へ返す。
    const std::wstring temporaryPath = m_webCampaign ? kWebProgressTempPath : kProgressTempPath;
    // finalPath は final パスを保持し、処理結果として呼び出し元へ返す。
    const std::wstring finalPath = m_webCampaign ? kWebProgressPath : kProgressPath;
    _wmkdir(directory.c_str());
    // stream は streamを保持し、条件を満たすか判定するために使う。
    std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);

    if (!stream) return false;

    // writeBoolArrayを用意する。
    auto writeBoolArray = [&stream](const char* key, const auto& values)
    {
        stream << key << '=';

        // valuesの要素数分を順に処理する。
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            if (i > 0) stream << ',';
            stream << (values[i] ? 1 : 0);
        }

        stream << '\n';
    };
    auto writeIntArray = [&stream](const char* key, const auto& values)
    {
        stream << key << '=';

        // valuesの要素数分を順に処理する。
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            if (i > 0) stream << ',';
            stream << values[i];
        }

        stream << '\n';
    };

    stream << "NARAKU_SAVE\n";
    stream << "version=" << kSaveVersion << '\n';
    if (m_webCampaign)
    {
        // 配置順でなく初期座標をキーにし、配置の追加や並べ替えで状態が移らないようにする。
        stream << "webCampaign=1\n";
        stream << "webHp=" << m_player.hp << '\n';
        stream << "webStamina=" << m_player.stamina << '\n';
        stream << "webMental=" << m_player.mental << '\n';
        for (std::size_t i = 0; i < m_webEnemySpawns.size(); ++i)
        {
            const auto& spawn = m_webEnemySpawns[i];
            const auto& enemy = m_enemies[i];
            if (!enemy.alive)
                stream << WebSpawnKey(enemy.type == EnemyType::Charger ? "charger" : "territory",
                    spawn.pos, spawn.feetWorldY) << '=' << enemy.respawnTimer << '\n';
        }
        for (const auto& point : m_miningPoints)
        {
            if (point.extractionCount > 0 || point.mined)
                stream << WebSpawnKey("mining", point.pos, point.webFloorY) << '='
                    << point.mined << ' ' << point.respawnTimer << ' ' << point.extractionCount << '\n';
        }
    }
    stream << "mapVersion=" << ReadCurrentMapVersion() << '\n';
    stream << "money=" << m_money << '\n';
    stream << "level=" << m_level << '\n';
    stream << "exp=" << m_currentExp << '\n';
    stream << "overflowExp=" << m_level100OverflowExp << '\n';
    stream << "protection=" << m_levelProtection << '\n';
    stream << std::fixed << std::setprecision(2) << "fullness=" << m_fullness << '\n';
    stream << "hydration=" << m_hydration << '\n';
    stream << "storedFood=" << m_storedFoodCount << '\n';
    stream << "loadoutFood=" << m_loadoutFoodCount << '\n';
    stream << "storedHeatedFood=" << m_storedHeatedFoodCount << '\n';
    stream << "loadoutHeatedFood=" << m_loadoutHeatedFoodCount << '\n';
    stream << "storedRationOne=" << m_storedRationOneCount << '\n';
    stream << "loadoutRationOne=" << m_loadoutRationOneCount << '\n';
    stream << "storedRawFish=" << m_storedRawFishCount << '\n';
    stream << "loadoutRawFish=" << m_loadoutRawFishCount << '\n';
    stream << "storedCookedFish=" << m_storedCookedFishCount << '\n';
    stream << "loadoutCookedFish=" << m_loadoutCookedFishCount << '\n';
    writeIntArray("storedRawSizedFish", m_storedRawSizedFish);
    writeIntArray("loadoutRawSizedFish", m_loadoutRawSizedFish);
    writeIntArray("storedCookedSizedFish", m_storedCookedSizedFish);
    writeIntArray("loadoutCookedSizedFish", m_loadoutCookedSizedFish);
    stream << "storedCartridges=" << m_storedCartridgeCount << '\n';
    stream << "loadoutCartridges=" << m_loadoutCartridgeCount << '\n';
    stream << "rationFullnessWard=" << m_rationFullnessWardTimer << '\n';
    stream << "rationHydrationPenalty=" << m_rationHydrationPenaltyTimer << '\n';
    stream << "unknownWeaponCooldown=" << m_unknownWeaponCooldownTimer << '\n';
    stream << "totalGameDay=" << m_totalGameDay << '\n';
    stream << "elapsedGameDays=" << m_elapsedGameDays << '\n';
    stream << "activeMeal=" << static_cast<int>(m_activeMeal) << '\n';
    stream << "mealBuffRemaining=" << m_mealBuffRemainingSeconds << '\n';
    stream << "equippedHead=" << static_cast<int>(m_equippedHeadArmor) << '\n';
    stream << "equippedBody=" << static_cast<int>(m_equippedBodyArmor) << '\n';
    stream << "equippedWeapon=" << static_cast<int>(m_equippedWeapon) << '\n';
    // kHeadIds は kHeadIdsの固定値。対応する処理の既定値や計算の基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(ArmorTier::Count)> kHeadIds = {
        "armor.leather.head", "armor.iron.head", "armor.relic_covered.head", "armor.relic_hardened.head",
        "armor.relic_enhanced.head", "armor.relic.head", "armor.unknown.head", "none"};
    // kBodyIds は kBodyIdsの固定値。対応する処理の既定値や計算の基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(ArmorTier::Count)> kBodyIds = {
        "armor.leather.body", "armor.iron.body", "armor.relic_covered.body", "armor.relic_hardened.body",
        "armor.relic_enhanced.body", "armor.relic.body", "armor.unknown.body", "none"};
    // kWeaponIds は kWeaponIdsの固定値。対応する処理の既定値や計算の基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(WeaponTier::Count)> kWeaponIds = {
        "weapon.pickaxe.rusty", "weapon.pickaxe.normal", "weapon.pickaxe.sturdy", "weapon.pickaxe.sharp",
        "weapon.pickaxe.relic", "weapon.unknown", "none"};
    stream << "equippedHeadId=" << kHeadIds[static_cast<std::size_t>(m_equippedHeadArmor)] << '\n';
    stream << "equippedBodyId=" << kBodyIds[static_cast<std::size_t>(m_equippedBodyArmor)] << '\n';
    stream << "equippedWeaponId=" << kWeaponIds[static_cast<std::size_t>(m_equippedWeapon)] << '\n';
    stream << "ownedEquipmentIds=";
    // wroteEquipmentId は wrote Equipment IDのフラグ。条件分岐の切り替えに使う。
    bool wroteEquipmentId = false;

    // m_ownedHeadArmorの要素数分を順に処理する。各回で wrote Equipment IDを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_ownedHeadArmor.size(); ++i) if (m_ownedHeadArmor[i])
    { if (wroteEquipmentId) stream << ','; stream << kHeadIds[i]; wroteEquipmentId = true; }
    // m_ownedBodyArmorの要素数分を順に処理する。各回で wrote Equipment IDを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_ownedBodyArmor.size(); ++i) if (m_ownedBodyArmor[i])
    { if (wroteEquipmentId) stream << ','; stream << kBodyIds[i]; wroteEquipmentId = true; }
    // m_ownedWeaponsの要素数分を順に処理する。各回で wrote Equipment IDを更新する。
    // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
    for (std::size_t i = 0; i < m_ownedWeapons.size(); ++i) if (m_ownedWeapons[i])
    { if (wroteEquipmentId) stream << ','; stream << kWeaponIds[i]; wroteEquipmentId = true; }
    stream << '\n';
    stream << "itemCounts="
        << "item.food=" << m_storedFoodCount << ','
        << "item.food.heated=" << m_storedHeatedFoodCount << ','
        << "item.ration.one=" << m_storedRationOneCount << ','
        << "item.fish.unknown.raw=" << m_storedRawFishCount << ','
        << "item.fish.unknown.cooked=" << m_storedCookedFishCount << ','
        << "item.cartridge=" << m_storedCartridgeCount;
    // m_storedRawSizedFishの要素数分を順に処理する。
    for (std::size_t i = 0; i < m_storedRawSizedFish.size(); ++i)
        stream << ",item.fish." << i << ".raw=" << m_storedRawSizedFish[i];
    // m_storedCookedSizedFishの要素数分を順に処理する。
    for (std::size_t i = 0; i < m_storedCookedSizedFish.size(); ++i)
        stream << ",item.fish." << i << ".cooked=" << m_storedCookedSizedFish[i];
    stream << '\n';
    stream << "nextOrder=" << m_nextRelicAcquisitionOrder << '\n';
    stream << "uniqueReturned=" << (m_uniqueRelicReturned ? 1 : 0) << '\n';
    stream << "firstReturnComplete=" << (m_firstReturnComplete ? 1 : 0) << '\n';
    stream << "uniqueCodex=" << (m_uniqueRelicCodexUnlocked ? 1 : 0) << '\n';
    stream << "uniqueAchievement=" << (m_uniqueRelicAchievementUnlocked ? 1 : 0) << '\n';
    stream << "uniqueStory=" << (m_uniqueRelicStoryUnlocked ? 1 : 0) << '\n';
    stream << "rank=" << static_cast<int>(m_adventurerRank) << '\n';
    stream << "maxReachedDepth=" << m_maxReachedDepth << '\n';
    stream << "questDebt=" << m_questDebt << '\n';
    stream << "deathRecoveryPending=" << (m_deathRecoveryPending ? 1 : 0) << '\n';
    stream << "deathRecoveryDepth=" << m_deathRecoveryDepth << '\n';
    stream << "deathRecoveryFee=" << m_deathRecoveryFee << '\n';
    stream << "deathRecoveryFood=" << m_pendingDeathRecoveryFood << '\n';
    stream << "deathRecoveryHeatedFood=" << m_pendingDeathRecoveryHeatedFood << '\n';
    stream << "deathRecoveryRationOne=" << m_pendingDeathRecoveryRationOne << '\n';
    stream << "deathRecoveryRawFish=" << m_pendingDeathRecoveryRawFish << '\n';
    stream << "deathRecoveryCookedFish=" << m_pendingDeathRecoveryCookedFish << '\n';
    writeIntArray("deathRecoveryRawSizedFish", m_pendingDeathRecoveryRawSizedFish);
    writeIntArray("deathRecoveryCookedSizedFish", m_pendingDeathRecoveryCookedSizedFish);
    stream << "deathRecoveryCartridges=" << m_pendingDeathRecoveryCartridges << '\n';
    stream << "deathRecoveryReason=" << m_pendingDeathReason << '\n';
    stream << "deathRecoveryLevelBefore=" << m_pendingDeathLevelBefore << '\n';
    stream << "deathRecoveryLevelAfter=" << m_pendingDeathLevelAfter << '\n';
    stream << "deathRecoveryProtection=" << m_pendingDeathProtectionConsumed << '\n';
    stream << "gameWeekSeconds=" << m_gameWeekSeconds << '\n';
    stream << "weekSeed=" << m_weekSeed << '\n';
    stream << "weekResetPending=" << (m_weekResetPending ? 1 : 0) << '\n';
    stream << "diveWorldSeed=" << m_diveWorldSeed << '\n';
    stream << "nextQuestId=" << m_nextQuestId << '\n';
    writeIntArray("directGateUses", m_directGateWeeklyUses);
    writeIntArray("directGateTargets", m_directGateTargetAreas);
    stream << "directGateTargetPositions=" << m_directGateTargetPositions[0].x << ',' << m_directGateTargetPositions[0].y
        << ',' << m_directGateTargetPositions[1].x << ',' << m_directGateTargetPositions[1].y << '\n';
    stream << "surfacePinCount=" << m_surfacePins.size() << '\n';

    // 地表 Pinsの要素数分を順に処理する。
    for (const Vec2& pin : m_surfacePins) stream << "surfacePin=" << pin.x << '|' << pin.y << '\n';
    writeBoolArray("identified", m_identifiedRelics);
    writeBoolArray("ownedHead", m_ownedHeadArmor);
    writeBoolArray("ownedBody", m_ownedBodyArmor);
    writeBoolArray("ownedWeapon", m_ownedWeapons);
    writeIntArray("loadoutRelics", m_loadoutRelics);
    stream << "relicCount=" << m_storedInventory.size() << '\n';

    // stored 所持品の要素数分を順に処理する。各回で replaceを処理する。
    for (const RelicItem& item : m_storedInventory)
    {
        // safeName は safe 名前を保持し、replace に渡すときに使う。
        std::string safeName = item.name;
        std::replace(safeName.begin(), safeName.end(), '|', '/');
        stream << "relic=" << static_cast<int>(item.type) << '|' << item.maxUses << '|' << item.remainingUses << '|'
            << item.acquisitionOrder << '|' << (item.broken ? 1 : 0) << '|' << (item.stabilized ? 1 : 0) << '|'
            << (item.autoTrigger ? 1 : 0) << '|' << safeName << '\n';
    }

    stream << "deathRecoveryRelicCount=" << m_pendingDeathRecoveryRelics.size() << '\n';

    // m_pendingDeathRecoveryRelicsの要素数分を順に処理する。各回で replaceを処理する。
    for (const RelicItem& item : m_pendingDeathRecoveryRelics)
    {
        // safeName は safe 名前を保持し、replace に渡すときに使う。
        std::string safeName = item.name;
        std::replace(safeName.begin(), safeName.end(), '|', '/');
        stream << "deathRecoveryRelic=" << static_cast<int>(item.type) << '|' << item.maxUses << '|'
            << item.remainingUses << '|' << item.acquisitionOrder << '|' << (item.broken ? 1 : 0) << '|'
            << (item.stabilized ? 1 : 0) << '|' << (item.autoTrigger ? 1 : 0) << '|' << safeName << '\n';
    }

    stream << "bottleCount=" << m_storedWaterBottles.size() << '\n';

    // stored 水場 Bottlesの要素数分を順に処理する。
    for (const WaterBottle& bottle : m_storedWaterBottles)
    {
        stream << "bottle=" << bottle.amount << '|' << bottle.foodPoisoningChance << '|'
            << static_cast<int>(bottle.quality) << '|' << (bottle.selectedForLoadout ? 1 : 0) << '\n';
    }

    stream << "deathRecoveryBottleCount=" << m_pendingDeathRecoveryBottles.size() << '\n';

    // m_pendingDeathRecoveryBottlesの要素数分を順に処理する。
    for (const WaterBottle& bottle : m_pendingDeathRecoveryBottles)
    {
        stream << "deathRecoveryBottle=" << bottle.amount << '|' << bottle.foodPoisoningChance << '|'
            << static_cast<int>(bottle.quality) << '|' << (bottle.selectedForLoadout ? 1 : 0) << '\n';
    }

    stream << "cookingKitCount=" << m_storedCookingKits.size() << '\n';

    // m_storedCookingKitsの要素数分を順に処理する。
    for (const CookingKit& kit : m_storedCookingKits)
    {
        stream << "cookingKit=" << kit.remainingUses << '|' << (kit.selectedForLoadout ? 1 : 0) << '\n';
    }

    stream << "portableLightCount=" << m_storedPortableLights.size() << '\n';

    // m_storedPortableLightsの要素数分を順に処理する。
    for (const PortableLight& light : m_storedPortableLights)
    {
        stream << "portableLight=" << light.remainingSeconds << '|' << (light.broken ? 1 : 0) << '|'
            << (light.selectedForLoadout ? 1 : 0) << '\n';
    }

    stream << "deathRecoveryCookingKitCount=" << m_pendingDeathRecoveryCookingKits.size() << '\n';

    // m_pendingDeathRecoveryCookingKitsの要素数分を順に処理する。
    for (const CookingKit& kit : m_pendingDeathRecoveryCookingKits)
    {
        stream << "deathRecoveryCookingKit=" << kit.remainingUses << '|'
            << (kit.selectedForLoadout ? 1 : 0) << '\n';
    }

    stream << "questCount=" << m_quests.size() << '\n';

    // m_questsの要素数分を順に処理する。
    for (const QuestRecord& quest : m_quests)
    {
        stream << "quest=" << quest.id << '|' << static_cast<int>(quest.type) << '|' << static_cast<int>(quest.status) << '|'
            << quest.targetDepth << '|' << quest.targetCount << '|' << quest.progress << '|' << quest.reward << '|'
            << quest.rewardItemType << '|' << quest.rewardItemCount << '|' << quest.targetRelicType << '|'
            << quest.targetEnemyType << '|' << quest.targetAreaIndex << '|'
            << quest.targetX << '|' << quest.targetZ << '|' << quest.targetLayerDepth << '|' << quest.remainingSeconds << '|'
            << quest.cooldownSeconds << '|' << quest.acceptedAcquisitionOrder << '|'
            << (quest.targetPositionReady ? 1 : 0) << '|' << (quest.targetInteracted ? 1 : 0) << '|'
            << (quest.specialReward ? 1 : 0) << '\n';
    }

    stream << "importantQuestCount=" << m_importantQuests.size() << '\n';

    // m_importantQuestsの要素数分を順に処理する。
    for (std::size_t index = 0; index < m_importantQuests.size(); ++index)
        stream << "importantQuest=" << index << '|' << static_cast<int>(m_importantQuests[index].status)
            << '|' << m_importantQuests[index].progress << '\n';
    stream << "promotionQuestCount=" << m_promotionQuests.size() << '\n';

    // m_promotionQuestsの要素数分を順に処理する。
    for (std::size_t index = 0; index < m_promotionQuests.size(); ++index)
    {
        const PromotionQuestRecord& quest = m_promotionQuests[index];
        stream << "promotionQuest=" << index << '|' << static_cast<int>(quest.status) << '|'
            << quest.acceptedAcquisitionOrder << '|' << quest.cashRelicProgress << '|'
            << quest.upgradeRelicProgress << '\n';
    }

    stream.close();

    if (!stream.good()) return false;
    if (!m_webCampaign && !SaveWeeklyWorld()) return false;

    // verifyを用意する。
    std::ifstream verify(temporaryPath, std::ios::binary);
    // verifyBuffer は verify バッファを保持し、関連する処理で状態や値を参照するために使う。
    std::ostringstream verifyBuffer;
    verifyBuffer << verify.rdbuf();
    // saved は str から取得した saved。後続処理を続けられるか判定するために使う。
    const std::string saved = verifyBuffer.str();

    if (!verify.good() && !verify.eof()) return false;
    if (saved.find("NARAKU_SAVE\nversion=" + std::to_string(kSaveVersion) + "\n") != 0 ||
        saved.find("\nmoney=") == std::string::npos || saved.find("\nlevel=") == std::string::npos ||
        saved.find("\nexp=") == std::string::npos || saved.find("\nfullness=") == std::string::npos ||
        saved.find("\nhydration=") == std::string::npos || saved.find("\nrelicCount=") == std::string::npos ||
        saved.find("\nbottleCount=") == std::string::npos || saved.find("\ncookingKitCount=") == std::string::npos ||
        saved.find("\nportableLightCount=") == std::string::npos ||
        saved.find("\nquestCount=") == std::string::npos || saved.find("\nimportantQuestCount=") == std::string::npos ||
        saved.find("\npromotionQuestCount=") == std::string::npos ||
        saved.find("\nstoredRationOne=") == std::string::npos ||
        saved.find("\nstoredRawFish=") == std::string::npos ||
        saved.find("\nstoredCookedFish=") == std::string::npos ||
        saved.find("\nstoredRawSizedFish=") == std::string::npos ||
        saved.find("\nstoredCartridges=") == std::string::npos ||
        saved.find("\ndirectGateUses=") == std::string::npos ||
        saved.find("\nsurfacePinCount=") == std::string::npos ||
        saved.find("\ndeathRecoveryPending=") == std::string::npos ||
        saved.find("\ndeathRecoveryRelicCount=") == std::string::npos ||
        saved.find("\ndeathRecoveryBottleCount=") == std::string::npos ||
        saved.find("\ndeathRecoveryCookingKitCount=") == std::string::npos) return false;
    verify.close();
    return MoveFileExW(temporaryPath.c_str(), finalPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

// CommitModeAfterSave の条件を判定して結果を返す。
bool SceneNaraku::CommitModeAfterSave(Mode targetMode, PresentationScene sourceScene)
{
    if (SaveProgress())
    {
        m_mode = targetMode;
        return true;
    }

    m_pendingModeAfterSave = targetMode;
    m_saveErrorPresentation = sourceScene;
    m_mode = Mode::SaveError;
    return false;
}

// 進行状況 Load データを読み取る。
bool SceneNaraku::ReadProgressLoadData(ProgressLoadData& outData) const
{
    std::ifstream stream(m_webCampaign ? kWebProgressPath : kProgressPath, std::ios::binary);

    if (!stream) return false;

    // magicを用意する。
    // magic は magicを保持し、条件を満たすか判定するために使う。
    std::string magic;
    std::getline(stream, magic);

    if (magic != "NARAKU_SAVE" && magic != "NARAKU_PROTO_SAVE") return false;

    // 線を用意する。
    // line は lineを保持し、条件を満たすか判定するために使う。
    std::string line;

    // 条件 (std::getline(stream, line)) を満たす間繰り返す。各回で push_backを処理する。outData.values[key]を更新する。
    while (std::getline(stream, line))
    {
        // separator は find から取得した separator。後続処理を続けられるか判定するために使う。
        const std::size_t separator = line.find('=');

        if (separator == std::string::npos) continue;
        // key は キーを保持し、配列や一覧の参照位置を指定する。
        const std::string key = line.substr(0, separator);
        // value は substr から取得した 値。後続の計算や参照に使う。
        const std::string value = line.substr(separator + 1);

        if (key == "relic") outData.relicLines.push_back(value);
        else if (key == "deathRecoveryRelic") outData.deathRecoveryRelicLines.push_back(value);
        else if (key == "bottle") outData.bottleLines.push_back(value);
        else if (key == "deathRecoveryBottle") outData.deathRecoveryBottleLines.push_back(value);
        else if (key == "cookingKit") outData.cookingKitLines.push_back(value);
        else if (key == "portableLight") outData.portableLightLines.push_back(value);
        else if (key == "deathRecoveryCookingKit") outData.deathRecoveryCookingKitLines.push_back(value);
        else if (key == "quest") outData.questLines.push_back(value);
        else if (key == "importantQuest") outData.importantQuestLines.push_back(value);
        else if (key == "promotionQuest") outData.promotionQuestLines.push_back(value);
        else if (key == "surfacePin") outData.surfacePinLines.push_back(value);
        else outData.values[key] = value;
    }

    return true;
}
// 進行状況 Load データの整合性を検証する。
bool SceneNaraku::ValidateProgressLoadData(ProgressLoadData& data, int& outVersion) const
{
    auto& values = data.values;

    if (!values.count("version") || !values.count("money") || !values.count("level"))
        return false;
    // version は stoi から取得した version。後続処理を続けられるか判定するために使う。
    const int version = std::stoi(values["version"]);
    outVersion = version;

    if (version != kSaveVersion && version != kPreviousSaveVersion)
        return false;
    if (!values.count("exp") || !values.count("fullness") || !values.count("hydration") || !values.count("relicCount") || !values.count("bottleCount") ||
        !values.count("cookingKitCount") || !values.count("rank") || !values.count("questCount") || !values.count("weekSeed") ||
        !values.count("importantQuestCount"))
        return false;
    if (version >= 13 &&
        (!values.count("deathRecoveryPending") || !values.count("deathRecoveryDepth") || !values.count("deathRecoveryFee") ||
         !values.count("deathRecoveryFood") || !values.count("deathRecoveryHeatedFood") || !values.count("deathRecoveryRelicCount") ||
         !values.count("deathRecoveryBottleCount") || !values.count("deathRecoveryCookingKitCount")))
    {
        return false;
    }

    if (version >= 6 && !values.count("promotionQuestCount"))
        return false;
    if (version >= 13 &&
        (!values.count("weekResetPending") || !values.count("diveWorldSeed") || !values.count("directGateUses") || !values.count("directGateTargets") ||
         !values.count("directGateTargetPositions") || !values.count("surfacePinCount") || !values.count("storedRationOne") ||
         !values.count("loadoutRationOne") || !values.count("storedRawFish") || !values.count("loadoutRawFish") || !values.count("storedCookedFish") ||
         !values.count("loadoutCookedFish") || !values.count("storedCartridges") || !values.count("loadoutCartridges") ||
         !values.count("deathRecoveryRationOne") || !values.count("deathRecoveryRawFish") || !values.count("deathRecoveryCookedFish") ||
         !values.count("deathRecoveryCartridges") || !values.count("storedRawSizedFish") || !values.count("loadoutRawSizedFish") ||
         !values.count("storedCookedSizedFish") || !values.count("loadoutCookedSizedFish") || !values.count("deathRecoveryRawSizedFish") ||
         !values.count("deathRecoveryCookedSizedFish") || !values.count("rationFullnessWard") || !values.count("rationHydrationPenalty") ||
         !values.count("unknownWeaponCooldown") || !values.count("portableLightCount") ||
         !values.count("totalGameDay") || !values.count("elapsedGameDays") || !values.count("activeMeal") ||
         !values.count("mealBuffRemaining") || !values.count("equippedHeadId") || !values.count("equippedBodyId") ||
         !values.count("equippedWeaponId") || !values.count("ownedEquipmentIds") || !values.count("itemCounts")))
        return false;
    return true;
}

// 進行状況 Scalar Valuesを反映する。
void SceneNaraku::ApplyProgressScalarValues(ProgressLoadData& data, int version)
{
    auto& values = data.values;
    m_money = std::max(0, std::stoi(values["money"]));
    m_level = std::max(1, std::min(100, std::stoi(values["level"])));
    m_currentExp = values.count("exp") ? std::max(0, std::stoi(values["exp"])) : 0;
    m_fullness = values.count("fullness") ? std::max(0.0f, std::min(kFullnessMaximum, std::stof(values["fullness"]))) : 75.0f;
    m_hydration = values.count("hydration") ? std::max(0.0f, std::min(kHydrationMaximum, std::stof(values["hydration"]))) : 70.0f;

    if (values.count("overflowExp"))
        m_level100OverflowExp = std::max<std::int64_t>(0, std::stoll(values["overflowExp"]));
    if (values.count("protection"))
        m_levelProtection = std::max(0, std::stoi(values["protection"]));
    if (values.count("storedFood"))
        m_storedFoodCount = std::max(0, std::stoi(values["storedFood"]));
    if (values.count("loadoutFood"))
        m_loadoutFoodCount = std::max(0, std::stoi(values["loadoutFood"]));
    if (values.count("storedHeatedFood"))
        m_storedHeatedFoodCount = std::max(0, std::stoi(values["storedHeatedFood"]));
    if (values.count("loadoutHeatedFood"))
        m_loadoutHeatedFoodCount = std::max(0, std::stoi(values["loadoutHeatedFood"]));
    if (values.count("storedRationOne"))
        m_storedRationOneCount = std::max(0, std::stoi(values["storedRationOne"]));
    if (values.count("loadoutRationOne"))
        m_loadoutRationOneCount = std::max(0, std::stoi(values["loadoutRationOne"]));
    if (values.count("storedRawFish"))
        m_storedRawFishCount = std::max(0, std::stoi(values["storedRawFish"]));
    if (values.count("loadoutRawFish"))
        m_loadoutRawFishCount = std::max(0, std::stoi(values["loadoutRawFish"]));
    if (values.count("storedCookedFish"))
        m_storedCookedFishCount = std::max(0, std::stoi(values["storedCookedFish"]));
    if (values.count("loadoutCookedFish"))
        m_loadoutCookedFishCount = std::max(0, std::stoi(values["loadoutCookedFish"]));
    if (values.count("storedCartridges"))
        m_storedCartridgeCount = std::max(0, std::stoi(values["storedCartridges"]));
    if (values.count("loadoutCartridges"))
        m_loadoutCartridgeCount = std::max(0, std::stoi(values["loadoutCartridges"]));
    if (values.count("rationFullnessWard"))
        m_rationFullnessWardTimer = std::max(0.0f, std::stof(values["rationFullnessWard"]));
    if (values.count("rationHydrationPenalty"))
        m_rationHydrationPenaltyTimer = std::max(0.0f, std::stof(values["rationHydrationPenalty"]));
    if (values.count("unknownWeaponCooldown"))
        m_unknownWeaponCooldownTimer = std::max(0.0f, std::stof(values["unknownWeaponCooldown"]));
    m_elapsedGameDays = values.count("elapsedGameDays") ? std::stoull(values["elapsedGameDays"]) :
        static_cast<std::uint64_t>(std::floor(std::max(0.0, std::stod(values["gameWeekSeconds"])) / kGameDaySeconds));
    m_totalGameDay = values.count("totalGameDay") ? std::max(1, std::min(9999, std::stoi(values["totalGameDay"]))) :
        static_cast<int>(std::min<std::uint64_t>(9999, m_elapsedGameDays + 1));
    if (values.count("activeMeal"))
    {
        // meal は stoi から取得した meal。後続の計算や参照に使う。
        const int meal = std::stoi(values["activeMeal"]);
        m_activeMeal = meal >= 0 && meal < static_cast<int>(MealId::Count) ? static_cast<MealId>(meal) : MealId::None;
    }
    else m_activeMeal = MealId::None;
    m_mealBuffRemainingSeconds = values.count("mealBuffRemaining") ?
        std::max(0.0f, std::stof(values["mealBuffRemaining"])) : 0.0f;
    if (m_mealBuffRemainingSeconds <= 0.0f) m_activeMeal = MealId::None;
    if (values.count("equippedHead"))
    {
        // equipped は stoi から取得した equipped。後続処理を続けられるか判定するために使う。
        int equipped = std::stoi(values["equippedHead"]);

        if (version == 8 && equipped == 6)
            equipped = static_cast<int>(ArmorTier::None);
        m_equippedHeadArmor = static_cast<ArmorTier>(std::max(0, std::min(static_cast<int>(ArmorTier::Count) - 1, equipped)));
    }

    if (values.count("equippedBody"))
    {
        // equipped は stoi から取得した equipped。後続処理を続けられるか判定するために使う。
        int equipped = std::stoi(values["equippedBody"]);

        if (version == 8 && equipped == 6)
            equipped = static_cast<int>(ArmorTier::None);
        m_equippedBodyArmor = static_cast<ArmorTier>(std::max(0, std::min(static_cast<int>(ArmorTier::Count) - 1, equipped)));
    }

    if (values.count("equippedWeapon"))
    {
        // equipped は stoi から取得した equipped。後続処理を続けられるか判定するために使う。
        int equipped = std::stoi(values["equippedWeapon"]);

        if (version == 8 && equipped == 5)
            equipped = static_cast<int>(WeaponTier::None);
        m_equippedWeapon = static_cast<WeaponTier>(std::max(0, std::min(static_cast<int>(WeaponTier::Count) - 1, equipped)));
    }

    if (values.count("nextOrder"))
        m_nextRelicAcquisitionOrder = std::max<std::uint64_t>(1, std::stoull(values["nextOrder"]));
    if (values.count("uniqueReturned"))
        m_uniqueRelicReturned = std::stoi(values["uniqueReturned"]) != 0;
    if (values.count("uniqueCodex"))
        m_uniqueRelicCodexUnlocked = std::stoi(values["uniqueCodex"]) != 0;
    if (values.count("uniqueAchievement"))
        m_uniqueRelicAchievementUnlocked = std::stoi(values["uniqueAchievement"]) != 0;
    if (values.count("uniqueStory"))
        m_uniqueRelicStoryUnlocked = std::stoi(values["uniqueStory"]) != 0;
    {
        // savedRank は stoi から取得した savedRank。後続処理を続けられるか判定するために使う。
        int savedRank = std::stoi(values["rank"]);

        if (version == kPreviousSaveVersion)
        {
            if (savedRank == 2) savedRank = static_cast<int>(AdventurerRank::Black);
            else if (savedRank == 3) savedRank = static_cast<int>(AdventurerRank::Purple);
        }

        m_adventurerRank = static_cast<AdventurerRank>(
            std::max(0, std::min(static_cast<int>(AdventurerRank::Count) - 1, savedRank)));
        m_maxReachedDepth = std::max(1, std::min(5, std::stoi(values["maxReachedDepth"])));
        m_questDebt = std::max(0, std::stoi(values["questDebt"]));
        m_gameWeekSeconds = std::max(0.0, std::min(kGameWeekSeconds, std::stod(values["gameWeekSeconds"])));
        m_weekSeed = std::max<std::uint64_t>(1, std::stoull(values["weekSeed"]));
        m_nextQuestId = std::max<std::uint64_t>(1, std::stoull(values["nextQuestId"]));
        m_weekResetPending = version >= 7 && values.count("weekResetPending") && std::stoi(values["weekResetPending"]) != 0;
        m_diveWorldSeed = version >= 7 && values.count("diveWorldSeed") ? std::max<std::uint64_t>(1, std::stoull(values["diveWorldSeed"])) : m_weekSeed;
    }

    if (version >= 5)
    {
        m_deathRecoveryPending = std::stoi(values["deathRecoveryPending"]) != 0;
        m_deathRecoveryDepth = std::max(0, std::min(5, std::stoi(values["deathRecoveryDepth"])));
        m_deathRecoveryFee = std::max(0, std::stoi(values["deathRecoveryFee"]));
        m_pendingDeathRecoveryFood = std::max(0, std::stoi(values["deathRecoveryFood"]));
        m_pendingDeathRecoveryHeatedFood = std::max(0, std::stoi(values["deathRecoveryHeatedFood"]));

        if (version >= 9)
        {
            m_pendingDeathRecoveryRationOne = std::max(0, std::stoi(values["deathRecoveryRationOne"]));
            m_pendingDeathRecoveryRawFish = std::max(0, std::stoi(values["deathRecoveryRawFish"]));
            m_pendingDeathRecoveryCookedFish = std::max(0, std::stoi(values["deathRecoveryCookedFish"]));
            m_pendingDeathRecoveryCartridges = std::max(0, std::stoi(values["deathRecoveryCartridges"]));
        }

        m_pendingDeathReason = values.count("deathRecoveryReason") ? values["deathRecoveryReason"] : std::string();
        m_pendingDeathLevelBefore =
            values.count("deathRecoveryLevelBefore") ? std::max(1, std::min(100, std::stoi(values["deathRecoveryLevelBefore"]))) : m_level;
        m_pendingDeathLevelAfter = values.count("deathRecoveryLevelAfter") ? std::max(1, std::min(100, std::stoi(values["deathRecoveryLevelAfter"]))) : m_level;
        m_pendingDeathProtectionConsumed = values.count("deathRecoveryProtection") ? std::max(0, std::stoi(values["deathRecoveryProtection"])) : 0;
    }

    // 現在 マップ Versionを用意する。
    // currentMapVersion は ReadCurrentMapVersion から取得した 現在 マップ Version。後続処理を続けられるか判定するために使う。
    const std::string currentMapVersion = ReadCurrentMapVersion();
    // savedMapVersion は saved マップ Versionを保持し、条件を満たすか判定するために使う。
    const std::string savedMapVersion = values.count("mapVersion") ? values["mapVersion"] : std::string();

    if (!m_webCampaign && savedMapVersion != currentMapVersion)
    {
        m_areas.clear();
        m_weeklyAreas.clear();
        m_weekResetPending = true;
        m_currentAreaIndex = -1;
        m_result = RunResult();
    }

    m_loadedMapVersion = currentMapVersion;
}

// 進行状況 Collectionsを反映する。
void SceneNaraku::ApplyProgressCollections(ProgressLoadData& data, int version)
{
    auto& values = data.values;
    const auto& relicLines = data.relicLines;
    const auto& deathRecoveryRelicLines = data.deathRecoveryRelicLines;
    const auto& bottleLines = data.bottleLines;
    const auto& deathRecoveryBottleLines = data.deathRecoveryBottleLines;
    const auto& cookingKitLines = data.cookingKitLines;
    const auto& portableLightLines = data.portableLightLines;
    const auto& deathRecoveryCookingKitLines = data.deathRecoveryCookingKitLines;
    const auto& surfacePinLines = data.surfacePinLines;
    auto readArray = [&values](const char* key, auto& target) {
        if (!values.count(key))
            return;
        std::istringstream input(values[key]);
        // token は tokenを保持し、条件を満たすか判定するために使う。
        std::string token;
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        std::size_t index = 0;

        // 条件 (std::getline(input, token, ',') && index < target.size()) を満たす間繰り返す。各回で target[index++]を更新する。
        while (std::getline(input, token, ',') && index < target.size())
        {
            target[index++] = std::stoi(token);
        }
    };
    readArray("identified", m_identifiedRelics);

    if (values.count("firstReturnComplete"))
        m_firstReturnComplete = values["firstReturnComplete"] == "1";
    else
        m_firstReturnComplete = m_uniqueRelicReturned ||
            std::any_of(m_identifiedRelics.begin(), m_identifiedRelics.end(), [](bool identified) { return identified; });
    readArray("ownedHead", m_ownedHeadArmor);
    readArray("ownedBody", m_ownedBodyArmor);
    readArray("ownedWeapon", m_ownedWeapons);
    readArray("loadoutRelics", m_loadoutRelics);
    // kHeadIds は kHeadIdsの固定値。findId に渡すときの基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(ArmorTier::Count)> kHeadIds = {
        "armor.leather.head", "armor.iron.head", "armor.relic_covered.head", "armor.relic_hardened.head",
        "armor.relic_enhanced.head", "armor.relic.head", "armor.unknown.head", "none"};
    // kBodyIds は kBodyIdsの固定値。findId に渡すときの基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(ArmorTier::Count)> kBodyIds = {
        "armor.leather.body", "armor.iron.body", "armor.relic_covered.body", "armor.relic_hardened.body",
        "armor.relic_enhanced.body", "armor.relic.body", "armor.unknown.body", "none"};
    // kWeaponIds は kWeaponIdsの固定値。findId に渡すときの基準にする。
    static constexpr std::array<const char*, static_cast<std::size_t>(WeaponTier::Count)> kWeaponIds = {
        "weapon.pickaxe.rusty", "weapon.pickaxe.normal", "weapon.pickaxe.sturdy", "weapon.pickaxe.sharp",
        "weapon.pickaxe.relic", "weapon.unknown", "none"};
    // findId は find IDを保持し、関連する処理で状態や値を参照するために使う。
    auto findId = [](const auto& ids, const std::string& value) -> int
    {
        // idsの要素数分を順に処理する。
        for (std::size_t i = 0; i < ids.size(); ++i) if (value == ids[i]) return static_cast<int>(i);
        return -1;
    };
    m_itemCountsById.clear();
    m_ownedEquipmentIds.clear();

    if (version >= 13)
    {
        std::istringstream itemInput(values["itemCounts"]);
        // entry は entryを保持し、配列や一覧の参照位置を指定する。
        std::string entry;

        // 条件 (std::getline(itemInput, entry, ',')) を満たす間繰り返す。各回で m_itemCountsById[entry.substr(0, separator)]を更新する。
        while (std::getline(itemInput, entry, ','))
        {
            // separator は separatorを保持し、配列や一覧の参照位置を指定する。
            const std::size_t separator = entry.rfind('=');

            if (separator == std::string::npos) throw std::runtime_error("invalid item id record");
            m_itemCountsById[entry.substr(0, separator)] = std::max(0, std::stoi(entry.substr(separator + 1)));
        }

        // itemCount は アイテム 件数を保持し、処理対象の数や範囲を決めるために使う。
        auto itemCount = [this](const std::string& id)
        { /* found は find から取得した found。処理結果として呼び出し元に返す。 */ const auto found = m_itemCountsById.find(id); return found == m_itemCountsById.end() ? 0 : found->second; };
        m_storedFoodCount = itemCount("item.food");
        m_storedHeatedFoodCount = itemCount("item.food.heated");
        m_storedRationOneCount = itemCount("item.ration.one");
        m_storedRawFishCount = itemCount("item.fish.unknown.raw");
        m_storedCookedFishCount = itemCount("item.fish.unknown.cooked");
        m_storedCartridgeCount = itemCount("item.cartridge");

        // m_storedRawSizedFishの要素数分を順に処理する。各回で m_storedRawSizedFish[i]を更新する。m_storedCookedSizedFish[i]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedRawSizedFish.size(); ++i)
        {
            m_storedRawSizedFish[i] = itemCount("item.fish." + std::to_string(i) + ".raw");
            m_storedCookedSizedFish[i] = itemCount("item.fish." + std::to_string(i) + ".cooked");
        }

        std::istringstream equipmentInput(values["ownedEquipmentIds"]);

        // 条件 (std::getline(equipmentInput, entry, ',')) を満たす間繰り返す。各回で insertを処理する。
        while (std::getline(equipmentInput, entry, ',')) if (!entry.empty()) m_ownedEquipmentIds.insert(entry);
        m_ownedHeadArmor.fill(false); m_ownedBodyArmor.fill(false); m_ownedWeapons.fill(false);

        // m_ownedEquipmentIdsの要素数分を順に処理する。各回で m_ownedHeadArmor[static_cast<std::size_t>(index)]を更新する。インデックスを更新する。
        for (const std::string& id : m_ownedEquipmentIds)
        {
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            int index = findId(kHeadIds, id); if (index >= 0) m_ownedHeadArmor[static_cast<std::size_t>(index)] = true;
            index = findId(kBodyIds, id); if (index >= 0) m_ownedBodyArmor[static_cast<std::size_t>(index)] = true;
            index = findId(kWeaponIds, id); if (index >= 0) m_ownedWeapons[static_cast<std::size_t>(index)] = true;
        }

        // head は findId から取得した head。後続処理を続けられるか判定するために使う。
        const int head = findId(kHeadIds, values["equippedHeadId"]);
        // body は findId から取得した body。後続処理を続けられるか判定するために使う。
        const int body = findId(kBodyIds, values["equippedBodyId"]);
        // weapon は findId から取得した weapon。後続処理を続けられるか判定するために使う。
        const int weapon = findId(kWeaponIds, values["equippedWeaponId"]);

        if (head < 0 || body < 0 || weapon < 0) throw std::runtime_error("unknown equipped item id");
        m_equippedHeadArmor = static_cast<ArmorTier>(head);
        m_equippedBodyArmor = static_cast<ArmorTier>(body);
        m_equippedWeapon = static_cast<WeaponTier>(weapon);
        m_equippedHeadId = values["equippedHeadId"];
        m_equippedBodyId = values["equippedBodyId"];
        m_equippedWeaponId = values["equippedWeaponId"];
    }
    else
    {
        // m_ownedHeadArmorの要素数分を順に処理する。各回で insertを処理する。
        for (std::size_t i = 0; i < m_ownedHeadArmor.size(); ++i) if (m_ownedHeadArmor[i]) m_ownedEquipmentIds.insert(kHeadIds[i]);
        // m_ownedBodyArmorの要素数分を順に処理する。各回で insertを処理する。
        for (std::size_t i = 0; i < m_ownedBodyArmor.size(); ++i) if (m_ownedBodyArmor[i]) m_ownedEquipmentIds.insert(kBodyIds[i]);
        // m_ownedWeaponsの要素数分を順に処理する。各回で insertを処理する。
        for (std::size_t i = 0; i < m_ownedWeapons.size(); ++i) if (m_ownedWeapons[i]) m_ownedEquipmentIds.insert(kWeaponIds[i]);
        m_equippedHeadId = kHeadIds[static_cast<std::size_t>(m_equippedHeadArmor)];
        m_equippedBodyId = kBodyIds[static_cast<std::size_t>(m_equippedBodyArmor)];
        m_equippedWeaponId = kWeaponIds[static_cast<std::size_t>(m_equippedWeapon)];
        m_itemCountsById = {
            {"item.food", m_storedFoodCount}, {"item.food.heated", m_storedHeatedFoodCount},
            {"item.ration.one", m_storedRationOneCount}, {"item.fish.unknown.raw", m_storedRawFishCount},
            {"item.fish.unknown.cooked", m_storedCookedFishCount}, {"item.cartridge", m_storedCartridgeCount}};
        // m_storedRawSizedFishの要素数分を順に処理する。各回で m_itemCountsById["item.fish." + std::to_string(i) + ".raw"]を更新する。m_itemCountsById["item.fish." + std::to_string(i) + ".cooked"]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedRawSizedFish.size(); ++i)
        {
            m_itemCountsById["item.fish." + std::to_string(i) + ".raw"] = m_storedRawSizedFish[i];
            m_itemCountsById["item.fish." + std::to_string(i) + ".cooked"] = m_storedCookedSizedFish[i];
        }
    }

    if (version >= 10)
    {
        readArray("storedRawSizedFish", m_storedRawSizedFish);
        readArray("loadoutRawSizedFish", m_loadoutRawSizedFish);
        readArray("storedCookedSizedFish", m_storedCookedSizedFish);
        readArray("loadoutCookedSizedFish", m_loadoutCookedSizedFish);
        readArray("deathRecoveryRawSizedFish", m_pendingDeathRecoveryRawSizedFish);
        readArray("deathRecoveryCookedSizedFish", m_pendingDeathRecoveryCookedSizedFish);
    }

    if (version == kPreviousSaveVersion)
    {
        // m_storedRawSizedFishの要素数分を順に処理する。各回で m_itemCountsById["item.fish." + std::to_string(i) + ".raw"]を更新する。m_itemCountsById["item.fish." + std::to_string(i) + ".cooked"]を更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < m_storedRawSizedFish.size(); ++i)
        {
            m_itemCountsById["item.fish." + std::to_string(i) + ".raw"] = m_storedRawSizedFish[i];
            m_itemCountsById["item.fish." + std::to_string(i) + ".cooked"] = m_storedCookedSizedFish[i];
        }
    }

    readArray("directGateUses", m_directGateWeeklyUses);
    readArray("directGateTargets", m_directGateTargetAreas);

    if (values.count("directGateTargetPositions"))
    {
        std::istringstream positions(values["directGateTargetPositions"]);
        // token は tokenを保持し、条件を満たすか判定するために使う。
        std::string token;
        // parsed は parsedを作業値として保持し、処理中に更新する。
        float parsed[4] = {};
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        int index = 0;

        // 条件 (std::getline(positions, token, ',') && index < 4) を満たす間繰り返す。各回で parsed[index++]を更新する。
        while (std::getline(positions, token, ',') && index < 4)
            parsed[index++] = std::stof(token);
        if (index == 4)
        {
            m_directGateTargetPositions[0] = {parsed[0], parsed[1]};
            m_directGateTargetPositions[1] = {parsed[2], parsed[3]};
        }
    }

    m_surfacePins.clear();

    // 地表 Pin Linesの要素数分を順に処理する。各回で push_backを処理する。
    for (const std::string& pinLine : surfacePinLines)
    {
        // separator は separatorを保持し、配列や一覧の参照位置を指定する。
        const std::size_t separator = pinLine.find('|');

        if (separator == std::string::npos)
            throw std::runtime_error("invalid surface pin");
        m_surfacePins.push_back({std::stof(pinLine.substr(0, separator)), std::stof(pinLine.substr(separator + 1))});
    }

    if (values.count("surfacePinCount") && std::stoull(values["surfacePinCount"]) != m_surfacePins.size())
        throw std::runtime_error("surface pin count mismatch");

    // clearを処理する。
    m_storedInventory.clear();

    // relicLinesの要素数分を順に処理する。各回で push_backを処理する。item.maxUsesを更新する。
    for (const std::string& relicLine : relicLines)
    {
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;
        std::istringstream input(relicLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() < 8)
            throw std::runtime_error("invalid relic record");
        // typeValue は stoi から取得した type 値。後続処理を続けられるか判定するために使う。
        const int typeValue = std::stoi(parts[0]);

        if (typeValue < 0 || typeValue >= static_cast<int>(RelicType::Count))
            throw std::runtime_error("invalid relic type");
        // item は CreateRelic から取得した アイテム。後続処理を続けられるか判定するために使う。
        RelicItem item = CreateRelic(static_cast<RelicType>(typeValue), parts[7]);
        item.maxUses = std::max(0, std::stoi(parts[1]));
        item.remainingUses = std::max(0, std::stoi(parts[2]));
        item.acquisitionOrder = std::stoull(parts[3]);
        item.broken = std::stoi(parts[4]) != 0;
        item.stabilized = std::stoi(parts[5]) != 0;
        item.autoTrigger = std::stoi(parts[6]) != 0;

        if (item.broken)
            item.value = 5;
        m_storedInventory.push_back(item);
    }

    if (values.count("relicCount") && static_cast<std::size_t>(std::stoull(values["relicCount"])) != m_storedInventory.size())
        throw std::runtime_error("relic count mismatch");

    // clearを処理する。
    m_pendingDeathRecoveryRelics.clear();

    // deathRecoveryRelicLinesの要素数分を順に処理する。各回で push_backを処理する。item.maxUsesを更新する。
    for (const std::string& relicLine : deathRecoveryRelicLines)
    {
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;
        std::istringstream input(relicLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() < 8)
            throw std::runtime_error("invalid death recovery relic record");
        // typeValue は stoi から取得した type 値。後続処理を続けられるか判定するために使う。
        const int typeValue = std::stoi(parts[0]);

        if (typeValue < 0 || typeValue >= static_cast<int>(RelicType::Count))
            throw std::runtime_error("invalid death recovery relic type");
        // item は CreateRelic から取得した アイテム。後続処理を続けられるか判定するために使う。
        RelicItem item = CreateRelic(static_cast<RelicType>(typeValue), parts[7]);
        item.maxUses = std::max(0, std::stoi(parts[1]));
        item.remainingUses = std::max(0, std::stoi(parts[2]));
        item.acquisitionOrder = std::stoull(parts[3]);
        item.broken = std::stoi(parts[4]) != 0;
        item.stabilized = true;
        item.autoTrigger = std::stoi(parts[6]) != 0;

        if (item.broken)
            item.value = 5;
        m_pendingDeathRecoveryRelics.push_back(item);
    }

    if (version >= 5 && static_cast<std::size_t>(std::stoull(values["deathRecoveryRelicCount"])) != m_pendingDeathRecoveryRelics.size())
    {
        throw std::runtime_error("death recovery relic count mismatch");
    }

    // clearを処理する。
    m_storedWaterBottles.clear();

    // bottleLinesの要素数分を順に処理する。各回で push_backを処理する。bottle.amountを更新する。
    for (const std::string& bottleLine : bottleLines)
    {
        std::istringstream input(bottleLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 4)
            throw std::runtime_error("invalid bottle record");
        // bottle は bottleを保持し、条件を満たすか判定するために使う。
        WaterBottle bottle;
        bottle.amount = std::max(0.0f, std::min(kWaterBottleCapacity, std::stof(parts[0])));
        bottle.foodPoisoningChance = std::max(0.0f, std::min(1.0f, std::stof(parts[1])));
        // quality は stoi から取得した quality。後続処理を続けられるか判定するために使う。
        const int quality = std::stoi(parts[2]);

        if (quality < static_cast<int>(WaterQuality::None) || quality > static_cast<int>(WaterQuality::Boiled))
            throw std::runtime_error("invalid water quality");
        bottle.quality = static_cast<WaterQuality>(quality);
        bottle.selectedForLoadout = std::stoi(parts[3]) != 0;

        if (bottle.amount <= 0.0f)
        {
            bottle.quality = WaterQuality::None;
            bottle.foodPoisoningChance = 0.0f;
        }

        m_storedWaterBottles.push_back(bottle);
    }

    if (values.count("bottleCount") && static_cast<std::size_t>(std::stoull(values["bottleCount"])) != m_storedWaterBottles.size())
        throw std::runtime_error("bottle count mismatch");

    // clearを処理する。
    m_pendingDeathRecoveryBottles.clear();

    // deathRecoveryBottleLinesの要素数分を順に処理する。各回で push_backを処理する。bottle.amountを更新する。
    for (const std::string& bottleLine : deathRecoveryBottleLines)
    {
        std::istringstream input(bottleLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 4)
            throw std::runtime_error("invalid death recovery bottle record");
        // bottle は bottleを保持し、条件を満たすか判定するために使う。
        WaterBottle bottle;
        bottle.amount = std::max(0.0f, std::min(kWaterBottleCapacity, std::stof(parts[0])));
        bottle.foodPoisoningChance = std::max(0.0f, std::min(1.0f, std::stof(parts[1])));
        // quality は stoi から取得した quality。後続処理を続けられるか判定するために使う。
        const int quality = std::stoi(parts[2]);

        if (quality < static_cast<int>(WaterQuality::None) || quality > static_cast<int>(WaterQuality::Boiled))
            throw std::runtime_error("invalid death recovery water quality");
        bottle.quality = static_cast<WaterQuality>(quality);
        bottle.selectedForLoadout = false;

        if (bottle.amount <= 0.0f)
        {
            bottle.quality = WaterQuality::None;
            bottle.foodPoisoningChance = 0.0f;
        }

        m_pendingDeathRecoveryBottles.push_back(bottle);
    }

    if (version >= 5 && static_cast<std::size_t>(std::stoull(values["deathRecoveryBottleCount"])) != m_pendingDeathRecoveryBottles.size())
    {
        throw std::runtime_error("death recovery bottle count mismatch");
    }

    // clearを処理する。
    m_storedCookingKits.clear();

    // cookingKitLinesの要素数分を順に処理する。各回で push_backを処理する。kit.remainingUsesを更新する。
    for (const std::string& kitLine : cookingKitLines)
    {
        std::istringstream input(kitLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 2)
            throw std::runtime_error("invalid cooking kit record");
        // kit は kitを作業値として保持し、処理中に更新する。
        CookingKit kit;
        kit.remainingUses = std::max(1, std::min(kCookingKitMaxUses, std::stoi(parts[0])));
        kit.selectedForLoadout = std::stoi(parts[1]) != 0;
        m_storedCookingKits.push_back(kit);
    }

    if (values.count("cookingKitCount") && static_cast<std::size_t>(std::stoull(values["cookingKitCount"])) != m_storedCookingKits.size())
        throw std::runtime_error("cooking kit count mismatch");

    // clearを処理する。
    m_storedPortableLights.clear();

    // portable 照明 Linesの要素数分を順に処理する。各回で push_backを処理する。light.remainingSecondsを更新する。
    for (const std::string& lightLine : portableLightLines)
    {
        std::istringstream input(lightLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 3)
            throw std::runtime_error("invalid portable light record");
        // light は 光を作業値として保持し、処理中に更新する。
        PortableLight light;
        light.remainingSeconds = std::max(0.0f, std::min(kPortableLightDuration, std::stof(parts[0])));
        light.broken = std::stoi(parts[1]) != 0 || light.remainingSeconds <= 0.0f;
        light.selectedForLoadout = std::stoi(parts[2]) != 0;
        m_storedPortableLights.push_back(light);
    }

    if (version >= 13 && static_cast<std::size_t>(std::stoull(values["portableLightCount"])) != m_storedPortableLights.size())
        throw std::runtime_error("portable light count mismatch");
    m_portableLights.clear();
    m_portableLightOn = false;

    // clearを処理する。
    m_pendingDeathRecoveryCookingKits.clear();

    // deathRecoveryCookingKitLinesの要素数分を順に処理する。各回で push_backを処理する。kit.remainingUsesを更新する。
    for (const std::string& kitLine : deathRecoveryCookingKitLines)
    {
        std::istringstream input(kitLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 2)
            throw std::runtime_error("invalid death recovery cooking kit record");
        // kit は kitを作業値として保持し、処理中に更新する。
        CookingKit kit;
        kit.remainingUses = std::max(1, std::min(kCookingKitMaxUses, std::stoi(parts[0])));
        kit.selectedForLoadout = false;
        m_pendingDeathRecoveryCookingKits.push_back(kit);
    }

    if (version >= 5 && static_cast<std::size_t>(std::stoull(values["deathRecoveryCookingKitCount"])) != m_pendingDeathRecoveryCookingKits.size())
    {
        throw std::runtime_error("death recovery cooking kit count mismatch");
    }

    if (m_deathRecoveryPending && (!HasPendingDeathRecoveryItems() || m_deathRecoveryDepth < 1 || m_deathRecoveryFee < 1))
    {
        throw std::runtime_error("invalid pending death recovery state");
    }
}

// 進行状況 Questsを反映する。
void SceneNaraku::ApplyProgressQuests(ProgressLoadData& data, int version)
{
    auto& values = data.values;
    const auto& questLines = data.questLines;
    const auto& importantQuestLines = data.importantQuestLines;
    const auto& promotionQuestLines = data.promotionQuestLines;
    m_quests.clear();

    // 依頼 Linesの要素数分を順に処理する。各回で push_backを処理する。quest.idを更新する。
    for (const std::string& questLine : questLines)
    {
        std::istringstream input(questLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != (version >= 13 ? 21u : 20u))
            throw std::runtime_error("invalid quest record");
        // quest は 依頼を作業値として保持し、処理中に更新する。
        QuestRecord quest;
        quest.id = std::stoull(parts[0]);
        // type は stoi から取得した type。後続処理を続けられるか判定するために使う。
        const int type = std::stoi(parts[1]);
        // status は stoi から取得した status。後続処理を続けられるか判定するために使う。
        const int status = std::stoi(parts[2]);

        if (type < 0 || type >= static_cast<int>(QuestType::Count) || status < 0 || status > static_cast<int>(QuestStatus::Cooldown))
            throw std::runtime_error("invalid quest enum");
        quest.type = static_cast<QuestType>(type);
        quest.status = static_cast<QuestStatus>(status);
        quest.targetDepth = std::max(1, std::min(5, std::stoi(parts[3])));
        quest.targetCount = std::max(1, std::stoi(parts[4]));
        quest.progress = std::max(0, std::stoi(parts[5]));
        quest.reward = std::max(0, std::stoi(parts[6]));
        quest.rewardItemType = std::stoi(parts[7]);
        quest.rewardItemCount = std::max(0, std::stoi(parts[8]));
        quest.targetRelicType = std::stoi(parts[9]);
        quest.targetEnemyType = std::stoi(parts[10]);
        quest.targetAreaIndex = std::stoi(parts[11]);
        quest.targetX = std::stof(parts[12]);
        quest.targetZ = std::stof(parts[13]);
        quest.targetLayerDepth = std::stof(parts[14]);
        quest.remainingSeconds = std::max(0.0, std::stod(parts[15]));
        quest.cooldownSeconds = std::max(0.0, std::stod(parts[16]));
        quest.acceptedAcquisitionOrder = std::stoull(parts[17]);
        quest.targetPositionReady = std::stoi(parts[18]) != 0;
        quest.targetInteracted = std::stoi(parts[19]) != 0;
        quest.specialReward = version >= 13 && std::stoi(parts[20]) != 0;
        m_quests.push_back(quest);
    }

    if (static_cast<std::size_t>(std::stoull(values["questCount"])) != m_quests.size())
        throw std::runtime_error("quest count mismatch");
    // important 依頼 Linesの要素数分を順に処理する。各回で push_backを処理する。m_importantQuests[index].statusを更新する。
    for (const std::string& questLine : importantQuestLines)
    {
        std::istringstream input(questLine);
        // part は partを保持し、条件を満たすか判定するために使う。
        std::string part;
        // parts は partsを保持し、条件を満たすか判定するために使う。
        std::vector<std::string> parts;

        // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
        while (std::getline(input, part, '|'))
            parts.push_back(part);
        if (parts.size() != 3)
            throw std::runtime_error("invalid important quest record");
        // index は インデックスを保持し、配列や一覧の参照位置を指定する。
        const std::size_t index = static_cast<std::size_t>(std::stoull(parts[0]));
        // status は stoi から取得した status。後続処理を続けられるか判定するために使う。
        const int status = std::stoi(parts[1]);

        if (index >= m_importantQuests.size() || status < 0 || status > static_cast<int>(ImportantQuestStatus::Claimed))
            throw std::runtime_error("invalid important quest enum");
        m_importantQuests[index].status = static_cast<ImportantQuestStatus>(status);
        m_importantQuests[index].progress = std::max(0, std::stoi(parts[2]));
    }

    if (static_cast<std::size_t>(std::stoull(values["importantQuestCount"])) != importantQuestLines.size() ||
        importantQuestLines.size() != m_importantQuests.size())
        throw std::runtime_error("important quest count mismatch");
    if (version >= 6)
    {
        m_promotionQuests.fill({});

        // promotion 依頼 Linesの要素数分を順に処理する。各回で push_backを処理する。quest.statusを更新する。
        for (const std::string& questLine : promotionQuestLines)
        {
            std::istringstream input(questLine);
            // part は partを保持し、条件を満たすか判定するために使う。
            std::string part;
            // parts は partsを保持し、条件を満たすか判定するために使う。
            std::vector<std::string> parts;

            // 条件 (std::getline(input, part, '|')) を満たす間繰り返す。各回で push_backを処理する。
            while (std::getline(input, part, '|'))
                parts.push_back(part);
            if (parts.size() != 5)
                throw std::runtime_error("invalid promotion quest record");
            // index は インデックスを保持し、配列や一覧の参照位置を指定する。
            const std::size_t index = static_cast<std::size_t>(std::stoull(parts[0]));
            // status は stoi から取得した status。後続処理を続けられるか判定するために使う。
            const int status = std::stoi(parts[1]);

            if (index >= m_promotionQuests.size() || status < 0 || status > static_cast<int>(PromotionQuestStatus::Claimed))
            {
                throw std::runtime_error("invalid promotion quest enum");
            }

            PromotionQuestRecord &quest = m_promotionQuests[index];
            quest.status = static_cast<PromotionQuestStatus>(status);
            quest.acceptedAcquisitionOrder = std::stoull(parts[2]);
            quest.cashRelicProgress = std::max(0, std::stoi(parts[3]));
            quest.upgradeRelicProgress = std::max(0, std::stoi(parts[4]));
        }

        if (static_cast<std::size_t>(std::stoull(values["promotionQuestCount"])) != promotionQuestLines.size() ||
            promotionQuestLines.size() != m_promotionQuests.size())
        {
            throw std::runtime_error("promotion quest count mismatch");
        }

        RefreshPromotionQuestAvailability();
    }
    else
    {
        InitializePromotionQuests();
    }
}

// セーブ書式を検証してから、能力値・所持品・クエストを順に復元する。
// 現行版は週の状態も読み込む。旧版は世界を再生成できるよう週更新待ちにする。
bool SceneNaraku::LoadProgress()
{
#if defined(NARAKU_EDITOR_BUILD)
    return false;
#endif
    // data はファイルから読み込んだ値の一時領域。検証が済んでから進行中の状態へ適用する。
    ProgressLoadData data;

    if (!ReadProgressLoadData(data)) return false;

    try
    {
        // version は versionを保持し、条件を満たすか判定するために使う。
        int version = 0;

        if (!ValidateProgressLoadData(data, version)) return false;
        ApplyProgressScalarValues(data, version);
        ApplyProgressCollections(data, version);
        ApplyProgressQuests(data, version);

        if (m_webCampaign)
        {
            if (version != kSaveVersion || data.values["webCampaign"] != "1") return false;
            const auto loadResource = [&](const char* key, float maximum)
            {
                const float value = std::stof(data.values.at(key));
                if (!std::isfinite(value)) throw std::runtime_error("Invalid Web campaign resource");
                return std::max(0.0f, std::min(maximum, value));
            };
            m_player.hp = loadResource("webHp", GetMaxHp());
            m_player.stamina = loadResource("webStamina", GetMaxStamina());
            m_player.mental = loadResource("webMental", GetMaxMental());
            for (auto& enemy : m_enemies)
            {
                const auto found = data.values.find(WebSpawnKey(
                    enemy.type == EnemyType::Charger ? "charger" : "territory", enemy.pos, enemy.feetWorldY));
                if (found == data.values.end()) continue;
                enemy.respawnTimer = std::stof(found->second);
                if (!std::isfinite(enemy.respawnTimer) || enemy.respawnTimer < 0.0f) return false;
                enemy.alive = false;
                enemy.hp = 0.0f;
            }
            for (auto& point : m_miningPoints)
            {
                const auto found = data.values.find(WebSpawnKey("mining", point.pos, point.webFloorY));
                if (found == data.values.end()) continue;
                std::istringstream saved(found->second);
                if (!(saved >> point.mined >> point.respawnTimer >> point.extractionCount) ||
                    !std::isfinite(point.respawnTimer) || point.respawnTimer < 0.0f) return false;
            }
        }
        else if (version == kSaveVersion && !m_weekResetPending) LoadWeeklyWorld();
        else if (version == kPreviousSaveVersion) m_weekResetPending = true;
    }
    catch (...)
    {
        InitializeNewProgress();
        return false;
    }

    return true;
}
// デバッグ プレイヤー Paramsを許容範囲へ収める。
void SceneNaraku::ClampDebugPlayerParams()
{
    // 速度、攻撃力、各種消費量、回復量は負値にしないよう安全側へ丸めます。
    m_debugPlayerParams.walkSpeed = std::max(0.0f, m_debugPlayerParams.walkSpeed);
    m_debugPlayerParams.runSpeed = std::max(0.0f, m_debugPlayerParams.runSpeed);
    m_debugPlayerParams.ropeSpeed = std::max(0.0f, m_debugPlayerParams.ropeSpeed);
    m_debugPlayerParams.attackPower = std::max(0.0f, m_debugPlayerParams.attackPower);
    m_debugPlayerParams.runCostPerSecond = std::max(0.0f, m_debugPlayerParams.runCostPerSecond);
    m_debugPlayerParams.ropeCostPerSecond = std::max(0.0f, m_debugPlayerParams.ropeCostPerSecond);
    m_debugPlayerParams.attackCost = std::max(0.0f, m_debugPlayerParams.attackCost);
    m_debugPlayerParams.attackStartup = std::max(0.0f, m_debugPlayerParams.attackStartup);
    m_debugPlayerParams.attackActive = std::max(0.01f, m_debugPlayerParams.attackActive);
    m_debugPlayerParams.attackRecovery = std::max(0.0f, m_debugPlayerParams.attackRecovery);
    m_debugPlayerParams.attackRange = std::max(0.05f, m_debugPlayerParams.attackRange);
    m_debugPlayerParams.attackHalfAngleDegrees = std::max(1.0f, std::min(180.0f, m_debugPlayerParams.attackHalfAngleDegrees));
    m_debugPlayerParams.attackSwingAngleDegrees = std::max(0.0f, std::min(180.0f, m_debugPlayerParams.attackSwingAngleDegrees));
    m_debugPlayerParams.showCharacterCollision = m_debugPlayerParams.showCharacterCollision >= 0.5f ? 1.0f : 0.0f;
    m_debugPlayerParams.showAttackCollision = m_debugPlayerParams.showAttackCollision >= 0.5f ? 1.0f : 0.0f;
    // clampColor は clamp 色を保持し、関連する処理で状態や値を参照するために使う。
    const auto clampColor = [](DirectX::XMFLOAT4& color)
    {
        color.x = std::max(0.0f, std::min(1.0f, color.x));
        color.y = std::max(0.0f, std::min(1.0f, color.y));
        color.z = std::max(0.0f, std::min(1.0f, color.z));
        color.w = std::max(0.0f, std::min(1.0f, color.w));
    };
    clampColor(m_debugPlayerParams.characterCollisionColor);
    clampColor(m_debugPlayerParams.attackCollisionColor);
    m_debugPlayerParams.miningCost = std::max(0.0f, m_debugPlayerParams.miningCost);
    m_debugPlayerParams.stepCost = std::max(0.0f, m_debugPlayerParams.stepCost);
    m_debugPlayerParams.jumpCost = std::max(0.0f, m_debugPlayerParams.jumpCost);
    m_debugPlayerParams.staminaRecoverPerSecond = std::max(0.0f, m_debugPlayerParams.staminaRecoverPerSecond);
    m_debugPlayerParams.upperLayerAlpha = std::max(0.0f, std::min(m_debugPlayerParams.upperLayerAlpha, 0.30f));
}
