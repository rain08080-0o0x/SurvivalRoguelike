#include "NarakuCombatData.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <cmath>
#include <Windows.h>

#undef min
#undef max

namespace
{
    using namespace NarakuCombat;

    // Trimを処理する。
    std::string Trim(const std::string& value)
    {
        // first は find_first_not_of から取得した 先頭。処理結果として呼び出し元に返す。
        const std::size_t first = value.find_first_not_of(" \t\r\n");

        if (first == std::string::npos) return {};
        // last は find_last_not_of から取得した 末尾。処理結果として呼び出し元に返す。
        const std::size_t last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    }

    // Boolを解析する。
    bool ParseBool(const std::string& value) { return value == "1" || value == "true"; }

    // Vec3を解析する。
    bool ParseVec3(const std::string& value, Vec3& out)
    {
        std::istringstream stream(value);
        // commaA は commaAを保持し、処理結果として呼び出し元へ返す。 commaB は commaBを保持し、処理結果として呼び出し元へ返す。
        char commaA = 0, commaB = 0;
        return static_cast<bool>(stream >> out.x >> commaA >> out.y >> commaB >> out.z) &&
            commaA == ',' && commaB == ',';
    }

    // Vec3Textを処理する。
    std::string Vec3Text(const Vec3& value)
    {
        // stream は streamを保持し、処理結果として呼び出し元へ返す。
        std::ostringstream stream;
        stream << value.x << ',' << value.y << ',' << value.z;
        return stream.str();
    }

    // ボックスを読み取る。
    bool ReadBox(std::istringstream& item, HitboxKey& box)
    {
        // part は partを保持し、処理結果として呼び出し元へ返す。
        std::string part;

        if (!std::getline(item, part, '|') || !ParseVec3(part, box.center)) return false;
        return std::getline(item, part, '|') && ParseVec3(part, box.size);
    }

    // ボックスを書き出す。
    void WriteBox(std::ostream& stream, const HitboxKey& box)
    {
        stream << Vec3Text(box.center) << '|' << Vec3Text(box.size);
    }

    // Legacyを変換する。
    void ConvertLegacy(AttackDefinition& attack)
    {
        if (attack.userKind == UserKind::Enemy)
        {
            // territory は territoryのフラグ。対象の状態を表すために使う。
            const bool territory = attack.userId == "enemy.territory";
            attack.defaultHurtbox = {0, {0, territory ? 0.7f : 0.6f, 0},
                {territory ? 0.5f : 0.4f, territory ? 0.7f : 0.6f, territory ? 0.5f : 0.4f}};
        }

        const auto add = [&](PhaseType type, int start, int end)
        {
            if (end < start) return;
            // phase は phaseを保持し、条件を満たすか判定するために使う。
            Phase phase;
            phase.type = type;
            phase.frames = end - start + 1;
            phase.hurtbox = attack.defaultHurtbox;
            phase.hasAttackBox = type == PhaseType::Attack && !attack.hitboxKeys.empty();

            if (phase.hasAttackBox)
            {
                phase.attackBox = NarakuCombat::EvaluateHitbox(attack, static_cast<float>(start));
                phase.attackBox.size = { phase.attackBox.size.x * 0.5f, phase.attackBox.size.y * 0.5f, phase.attackBox.size.z * 0.5f };

                // frameがphase.frames未満の範囲を順に処理する。各回で key.frameを更新する。key.hurtboxを更新する。
                // frame は フレームを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int frame = 0; frame < phase.frames; ++frame)
                {
                    // key は キーを作業値として保持し、処理中に更新する。
                    FrameKey key;
                    key.frame = frame;
                    key.hurtbox = phase.hurtbox;
                    key.attackBox = NarakuCombat::EvaluateHitbox(attack, static_cast<float>(start + frame));
                    key.attackBox.size = { key.attackBox.size.x * 0.5f, key.attackBox.size.y * 0.5f, key.attackBox.size.z * 0.5f };
                    phase.keys.push_back(key);
                }
            }

            attack.phases.push_back(phase);
        };
        add(PhaseType::Startup, 0, attack.attackStartFrame - 1);
        add(PhaseType::Attack, attack.attackStartFrame, attack.attackEndFrame);
        add(PhaseType::Recovery, attack.attackEndFrame + 1, attack.totalFrames - 1);
        attack.dataType = DataType::Attack;
    }

    // Lerpを処理する。
    Vec3 Lerp(const Vec3& a, const Vec3& b, float t)
    {
        return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
    }

    // result.frameを更新する。result.centerを更新する。
    template<class T, class GetFrame>
    T EvaluateKeys(const std::vector<T>& keys, float frame, GetFrame getFrame)
    {
        if (keys.empty()) return {};
        if (frame <= static_cast<float>(getFrame(keys.front()))) return keys.front();
        if (frame >= static_cast<float>(getFrame(keys.back()))) return keys.back();
        // keysの要素数分を順に処理する。各回で result.frameを更新する。result.centerを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 1; i < keys.size(); ++i)
        {
            if (frame > static_cast<float>(getFrame(keys[i]))) continue;
            const T& a = keys[i - 1];
            const T& b = keys[i];
            const float span = static_cast<float>(getFrame(b) - getFrame(a));
            // t は tを保持し、Lerp に渡すときに使う。
            const float t = span <= 0.0f ? 0.0f : (frame - static_cast<float>(getFrame(a))) / span;
            // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
            T result = a;
            result.frame = static_cast<int>(frame);
            result.center = Lerp(a.center, b.center, t);
            result.size = Lerp(a.size, b.size, t);
            return result;
        }

        return keys.back();
    }
}

namespace NarakuCombat
{
    // モデルを保存する。
    bool SaveModel(const std::string& path, const ModelDefinition& value, std::string* error)
    {
        std::ofstream stream(path, std::ios::trunc);

        if (!stream) { if (error) *error = "cannot open model definition: " + path; return false; }
        stream << "type=model\nversion=1\nid=" << value.id << "\npath=" << value.filePath
            << "\nscale=" << value.scale << "\nzFlip=" << (value.zFlip ? 1 : 0) << '\n';
        return stream.good();
    }

    // 攻撃を保存する。
    bool SaveAttack(const std::string& path, const AttackDefinition& value, std::string* error)
    {
        std::ofstream stream(path, std::ios::trunc);

        if (!stream) { if (error) *error = "cannot open attack definition: " + path; return false; }
        stream << "type=attack\nversion=2\nid=" << value.id << "\nname=" << value.displayName
            << "\nuserKind=" << static_cast<int>(value.userKind) << "\nuserId=" << value.userId
            << "\npresentation=" << static_cast<int>(value.presentation) << "\nmodelId=" << value.modelId
            << "\nanimationPath=" << value.animationPath << "\nanimationClip=" << value.animationClip
            << "\nspriteStart=" << value.spriteStartFrame << "\nspriteCount=" << value.spriteFrameCount
            << "\ntotalFrames=" << value.totalFrames << "\nfps=" << value.framesPerSecond
            << "\nparryStart=" << value.parryStartFrame
            << "\nparryEnd=" << value.parryEndFrame << "\nmovementStart=" << value.movementStartFrame
            << "\nmovementEnd=" << value.movementEndFrame << "\nturnStart=" << value.turnStartFrame
            << "\nturnEnd=" << value.turnEndFrame << "\ncomboStart=" << value.comboInputStartFrame
            << "\ncomboEnd=" << value.comboInputEndFrame << "\ndodgeStart=" << value.dodgeCancelStartFrame
            << "\ndodgeEnd=" << value.dodgeCancelEndFrame << "\nnextAttack=" << value.nextAttackId
            << "\ndamage=" << value.damageMultiplier << "\nknockback=" << value.knockback
            << "\nstamina=" << value.staminaCost << "\ncooldown=" << value.cooldownSeconds
            << "\npiercesWalls=" << (value.piercesWalls ? 1 : 0)
            << "\npiercesEnemies=" << (value.piercesEnemies ? 1 : 0)
            << "\nsingleHit=" << (value.singleHitPerTarget ? 1 : 0) << '\n';
        // value.transformKeysの要素数分を順に処理する。
        for (const TransformKey& key : value.transformKeys)
            stream << "transform=" << key.frame << '|' << Vec3Text(key.position) << '|'
                << Vec3Text(key.rotationDegrees) << '|' << Vec3Text(key.scale) << '\n';
        stream << "dataType=" << static_cast<int>(value.dataType) << "\ncompleted=" << value.completed << "\ndefaultHurtbox=";
        WriteBox(stream, value.defaultHurtbox); stream << '\n';

        // value.phasesの要素数分を順に処理する。各回で ボックスを書き出す。
        for (const Phase& phase : value.phases)
        {
            stream << "phase=" << static_cast<int>(phase.type) << '|' << phase.frames << '|' << phase.hasAttackBox << '|';
            WriteBox(stream, phase.hurtbox); stream << '|'; WriteBox(stream, phase.attackBox); stream << '\n';

            // phase.keysの要素数分を順に処理する。各回で ボックスを書き出す。
            for (const FrameKey& key : phase.keys)
            {
                stream << "frameKey=" << key.frame << '|'; WriteBox(stream, key.hurtbox);
                stream << '|'; WriteBox(stream, key.attackBox); stream << '\n';
            }
        }

        return stream.good();
    }

    // モデルを読み込む。
    bool LoadModel(const std::string& path, ModelDefinition& outValue, std::string* error)
    {
        std::ifstream stream(path);

        if (!stream) { if (error) *error = "cannot open model definition: " + path; return false; }
        // value は 値を保持し、条件を満たすか判定するために使う。
        ModelDefinition value;
        // line は lineを保持し、条件を満たすか判定するために使う。
        std::string line;

        try
        {
            // 条件 (std::getline(stream, line)) を満たす間繰り返す。各回で value.idを更新する。value.filePathを更新する。
            while (std::getline(stream, line))
            {
                // split は find から取得した split。後続処理を続けられるか判定するために使う。
                const std::size_t split = line.find('=');

                if (split == std::string::npos) continue;
                // key は Trim から取得した キー。後続処理を続けられるか判定するために使う。
                const std::string key = Trim(line.substr(0, split));
                // data は Trim から取得した データ。stof に渡すときに使う。
                const std::string data = Trim(line.substr(split + 1));

                if (key == "id") value.id = data;
                else if (key == "path") value.filePath = data;
                else if (key == "scale") value.scale = std::stof(data);
                else if (key == "zFlip") value.zFlip = ParseBool(data);
            }
        }
        catch (...) { if (error) *error = "invalid model definition: " + path; return false; }
        if (value.id.empty() || value.filePath.empty()) { if (error) *error = "model id/path is empty: " + path; return false; }
        value.sourcePath = path;
        outValue = value;
        return true;
    }

    // 攻撃を読み込む。
    bool LoadAttack(const std::string& path, AttackDefinition& outValue, std::string* error)
    {
        std::ifstream stream(path);

        if (!stream) { if (error) *error = "cannot open attack definition: " + path; return false; }
        // value は 値を保持し、条件を満たすか判定するために使う。
        AttackDefinition value;
        // version は versionを保持し、条件を満たすか判定するために使う。
        int version = 1;
        // line は lineを保持し、条件を満たすか判定するために使う。
        std::string line;

        try
        {
            // 条件 (std::getline(stream, line)) を満たす間繰り返す。各回で versionを更新する。value.dataTypeを更新する。
            while (std::getline(stream, line))
            {
                // split は find から取得した split。後続処理を続けられるか判定するために使う。
                const std::size_t split = line.find('=');

                if (split == std::string::npos) continue;
                // key は Trim から取得した キー。後続処理を続けられるか判定するために使う。
                const std::string key = Trim(line.substr(0, split));
                // data は Trim から取得した データ。stoi に渡すときに使う。
                const std::string data = Trim(line.substr(split + 1));

                if (key == "version") version = std::stoi(data);
                else if (key == "dataType") value.dataType = static_cast<DataType>(std::stoi(data));
                else if (key == "completed") value.completed = ParseBool(data);
                else if (key == "defaultHurtbox")
                {
                    std::istringstream item(data);

                    if (!ReadBox(item, value.defaultHurtbox)) throw 1;
                }
                else if (key == "phase")
                {
                    std::istringstream item(data); /* part は partを保持し、条件を満たすか判定するために使う。 */ std::string part; /* phase は phaseを保持し、条件を満たすか判定するために使う。 */ Phase phase;
                    std::getline(item, part, '|'); phase.type = static_cast<PhaseType>(std::stoi(part));
                    std::getline(item, part, '|'); phase.frames = std::stoi(part);
                    std::getline(item, part, '|'); phase.hasAttackBox = ParseBool(part);

                    if (!ReadBox(item, phase.hurtbox) || !ReadBox(item, phase.attackBox)) throw 1;
                    value.phases.push_back(phase);
                }
                else if (key == "frameKey")
                {
                    if (value.phases.empty()) throw 1;
                    std::istringstream item(data); /* part は partを保持し、条件を満たすか判定するために使う。 */ std::string part; /* frame は フレームを保持し、処理結果として呼び出し元へ返す。 */ FrameKey frame;
                    std::getline(item, part, '|'); frame.frame = std::stoi(part);

                    if (!ReadBox(item, frame.hurtbox) || !ReadBox(item, frame.attackBox)) throw 1;
                    value.phases.back().keys.push_back(frame);
                }
                else if (key == "id") value.id = data;
                else if (key == "name") value.displayName = data;
                else if (key == "userKind") value.userKind = static_cast<UserKind>(std::stoi(data));
                else if (key == "userId") value.userId = data;
                else if (key == "presentation") value.presentation = static_cast<PresentationKind>(std::stoi(data));
                else if (key == "modelId") value.modelId = data;
                else if (key == "animationPath") value.animationPath = data;
                else if (key == "animationClip") value.animationClip = data;
                else if (key == "spriteStart") value.spriteStartFrame = std::stoi(data);
                else if (key == "spriteCount") value.spriteFrameCount = std::stoi(data);
                else if (key == "totalFrames") value.totalFrames = std::stoi(data);
                else if (key == "fps") value.framesPerSecond = std::stoi(data);
                else if (key == "telegraphStart") value.telegraphStartFrame = std::stoi(data);
                else if (key == "attackStart") value.attackStartFrame = std::stoi(data);
                else if (key == "attackEnd") value.attackEndFrame = std::stoi(data);
                else if (key == "parryStart") value.parryStartFrame = std::stoi(data);
                else if (key == "parryEnd") value.parryEndFrame = std::stoi(data);
                else if (key == "movementStart") value.movementStartFrame = std::stoi(data);
                else if (key == "movementEnd") value.movementEndFrame = std::stoi(data);
                else if (key == "turnStart") value.turnStartFrame = std::stoi(data);
                else if (key == "turnEnd") value.turnEndFrame = std::stoi(data);
                else if (key == "comboStart") value.comboInputStartFrame = std::stoi(data);
                else if (key == "comboEnd") value.comboInputEndFrame = std::stoi(data);
                else if (key == "dodgeStart") value.dodgeCancelStartFrame = std::stoi(data);
                else if (key == "dodgeEnd") value.dodgeCancelEndFrame = std::stoi(data);
                else if (key == "nextAttack") value.nextAttackId = data;
                else if (key == "damage") value.damageMultiplier = std::stof(data);
                else if (key == "knockback") value.knockback = std::stof(data);
                else if (key == "stamina") value.staminaCost = std::stof(data);
                else if (key == "cooldown") value.cooldownSeconds = std::stof(data);
                else if (key == "piercesWalls") value.piercesWalls = ParseBool(data);
                else if (key == "piercesEnemies") value.piercesEnemies = ParseBool(data);
                else if (key == "singleHit") value.singleHitPerTarget = ParseBool(data);
                else if (key == "transform")
                {
                    std::istringstream item(data); /* part は partを保持し、条件を満たすか判定するために使う。 */ std::string part; /* frame は フレームを保持し、処理結果として呼び出し元へ返す。 */ TransformKey frame;
                    std::getline(item, part, '|'); frame.frame = std::stoi(part);
                    std::getline(item, part, '|'); if (!ParseVec3(part, frame.position)) throw 1;
                    std::getline(item, part, '|'); if (!ParseVec3(part, frame.rotationDegrees)) throw 1;
                    std::getline(item, part, '|'); if (!ParseVec3(part, frame.scale)) throw 1;
                    value.transformKeys.push_back(frame);
                }
                else if (key == "hitbox")
                {
                    std::istringstream item(data); /* part は partを保持し、条件を満たすか判定するために使う。 */ std::string part; /* frame は フレームを保持し、処理結果として呼び出し元へ返す。 */ HitboxKey frame;
                    std::getline(item, part, '|'); frame.frame = std::stoi(part);
                    std::getline(item, part, '|'); if (!ParseVec3(part, frame.center)) throw 1;
                    std::getline(item, part, '|'); if (!ParseVec3(part, frame.size)) throw 1;
                    value.hitboxKeys.push_back(frame);
                }
            }
        }
        catch (...) { if (error) *error = "invalid attack definition: " + path; return false; }
        std::sort(value.transformKeys.begin(), value.transformKeys.end(), [](const auto& a, const auto& b) { return a.frame < b.frame; });
        std::sort(value.hitboxKeys.begin(), value.hitboxKeys.end(), [](const auto& a, const auto& b) { return a.frame < b.frame; });

        if (version == 1) ConvertLegacy(value);
        // value.phasesの要素数分を順に処理する。各回で sortを処理する。
        for (Phase& phase : value.phases)
            std::sort(phase.keys.begin(), phase.keys.end(), [](const FrameKey& a, const FrameKey& b) { return a.frame < b.frame; });
        if (value.id.empty()) { if (error) *error = "attack id is empty: " + path; return false; }
        // validation は validationを保持し、Validate に渡すときに使う。
        Catalog validation;
        validation.attacks.push_back(value);
        validation.attacks.back().nextAttackId.clear();

        if (!value.modelId.empty()) validation.models.push_back({{}, value.modelId, "reference"});
        // issues は Validate から取得した issues。後続処理を続けられるか判定するために使う。
        const auto issues = Validate(validation);

        if (version < 1 || version > 2 || !issues.empty())
        {
            if (error) *error = issues.empty() ? u8"未対応の攻撃データ形式です: " + path : issues.front();
            return false;
        }

        value.sourcePath = path;
        outValue = value;
        return true;
    }

    // Catalogを読み込む。
    bool LoadCatalog(const std::string& directory, Catalog& outCatalog, std::string* error)
    {
        // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
        Catalog result;
        // pattern は patternを保持し、FindFirstFileA に渡すときに使う。
        const std::string pattern = directory + "\\*";
        // findData は find データを保持し、条件を満たすか判定するために使う。
        WIN32_FIND_DATAA findData = {};
        // find は FindFirstFileA から取得した find。後続処理を続けられるか判定するために使う。
        HANDLE find = FindFirstFileA(pattern.c_str(), &findData);

        if (find == INVALID_HANDLE_VALUE)
        {
            if (error) *error = "combat data directory is missing: " + directory;
            return false;
        }

        // loadIssues は loadIssuesを保持し、insert に渡すときに使う。
        std::vector<std::string> loadIssues;
        // 条件 (FindNextFileA(find, &findData)) を満たす間繰り返す。各回で push_backを処理する。
        do
        {
            if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
            // name は 名前を保持し、関連する処理で状態や値を参照するために使う。
            const std::string name = findData.cFileName;
            // dot は find_last_of から取得した dot。substr に渡すときに使う。
            const std::size_t dot = name.find_last_of('.');
            // extension は extensionを保持し、条件を満たすか判定するために使う。
            const std::string extension = dot == std::string::npos ? std::string() : name.substr(dot);
            // path は パスを保持し、条件を満たすか判定するために使う。
            const std::string path = directory + "\\" + name;
            // localError は local エラーを保持し、条件を満たすか判定するために使う。
            std::string localError;

            if (extension == ".nmodel")
            {
                // value は 値を保持し、条件を満たすか判定するために使う。
                ModelDefinition value;

                if (!LoadModel(path, value, &localError)) loadIssues.push_back(localError);
                else result.models.push_back(value);
            }
            else if (extension == ".nattack")
            {
                // value は 値を保持し、条件を満たすか判定するために使う。
                AttackDefinition value;

                if (!LoadAttack(path, value, &localError)) loadIssues.push_back(localError);
                else result.attacks.push_back(value);
            }
        } while (FindNextFileA(find, &findData));
        FindClose(find);
        // validationIssues は Validate から取得した validationIssues。insert に渡すときに使う。
        const std::vector<std::string> validationIssues = Validate(result);
        loadIssues.insert(loadIssues.end(), validationIssues.begin(), validationIssues.end());

        if (error)
        {
            error->clear();

            // loadIssuesの要素数分を順に処理する。各回で *errorを更新する。
            for (const std::string& issue : loadIssues)
            {
                if (!error->empty()) *error += "\n";
                *error += issue;
            }
        }

        outCatalog = std::move(result);
        return true;
    }

    // push_backを処理する。previousを更新する。
    std::vector<std::string> Validate(const Catalog& catalog)
    {
        // issues は issuesを保持し、処理結果として呼び出し元へ返す。
        std::vector<std::string> issues;
        // modelIds は モデル Idsを保持し、条件を満たすか判定するために使う。 attackIds は 攻撃 Idsを保持し、条件を満たすか判定するために使う。
        std::unordered_set<std::string> modelIds, attackIds;

        // catalog.modelsの要素数分を順に処理する。各回で push_backを処理する。
        for (const ModelDefinition& model : catalog.models)
        {
            if (model.id.empty() || model.filePath.empty()) issues.push_back("model id/path is empty");
            else if (!modelIds.insert(model.id).second) issues.push_back("duplicate model id: " + model.id);
        }

        // catalog.attacksの要素数分を順に処理する。各回で push_backを処理する。previousを更新する。
        for (const AttackDefinition& attack : catalog.attacks)
        {
            if (attack.id.empty()) { issues.push_back("attack id is empty"); continue; }
            if (!attackIds.insert(attack.id).second) issues.push_back("duplicate attack id: " + attack.id);
            if (attack.totalFrames <= 0 || attack.framesPerSecond <= 0) issues.push_back("invalid frames: " + attack.id);
            if (PhaseFrames(attack) > attack.totalFrames) issues.push_back(u8"区間が最大フレームを超えています: " + attack.id);
            if (static_cast<int>(attack.dataType) < 0 || static_cast<int>(attack.dataType) > 4)
                issues.push_back(u8"データタイプが無効です: " + attack.id);
            // validBox は 有効 Boxを保持し、条件を満たすか判定するために使う。
            const auto validBox = [](const HitboxKey& box)
            {
                return std::isfinite(box.center.x) && std::isfinite(box.center.y) && std::isfinite(box.center.z) &&
                    std::isfinite(box.size.x) && std::isfinite(box.size.y) && std::isfinite(box.size.z) &&
                    box.size.x >= 0 && box.size.y >= 0 && box.size.z >= 0;
            };

            if (!validBox(attack.defaultHurtbox)) issues.push_back(u8"既存ヒットボックスが無効です: " + attack.id);
            // attack.phasesの要素数分を順に処理する。各回で push_backを処理する。previousを更新する。
            for (const Phase& phase : attack.phases)
            {
                if (phase.frames < 1 || static_cast<int>(phase.type) < 0 || static_cast<int>(phase.type) > 4 ||
                    !validBox(phase.hurtbox) || !validBox(phase.attackBox))
                    issues.push_back(u8"フレーム区間が無効です: " + attack.id);
                // previous は 直前を保持し、条件を満たすか判定するために使う。
                int previous = -1;

                // phase.keysの要素数分を順に処理する。各回で push_backを処理する。previousを更新する。
                for (const FrameKey& key : phase.keys)
                {
                    if (key.frame <= previous || key.frame < 0 || key.frame >= phase.frames ||
                        !validBox(key.hurtbox) || !validBox(key.attackBox))
                        issues.push_back(u8"フレーム個別設定が無効です: " + attack.id);
                    previous = key.frame;
                }
            }

            if (!attack.modelId.empty() && modelIds.find(attack.modelId) == modelIds.end()) issues.push_back("unknown model id: " + attack.modelId);
        }

        // catalog.attacksの要素数分を順に処理する。各回で push_backを処理する。
        for (const AttackDefinition& attack : catalog.attacks)
            if (!attack.nextAttackId.empty() && attackIds.find(attack.nextAttackId) == attackIds.end())
                issues.push_back("unknown next attack id: " + attack.nextAttackId);
        return issues;
    }

    // モデルを検索する。
    const ModelDefinition* FindModel(const Catalog& catalog, const std::string& id)
    {
        // found は find_if から取得した found。処理結果として呼び出し元に返す。
        const auto found = std::find_if(catalog.models.begin(), catalog.models.end(), [&](const auto& value) { return value.id == id; });
        return found == catalog.models.end() ? nullptr : &*found;
    }

    // 攻撃を検索する。
    const AttackDefinition* FindAttack(const Catalog& catalog, const std::string& id)
    {
        // found は find_if から取得した found。処理結果として呼び出し元に返す。
        const auto found = std::find_if(catalog.attacks.begin(), catalog.attacks.end(), [&](const auto& value) { return value.id == id; });
        return found == catalog.attacks.end() ? nullptr : &*found;
    }

    // result.frameを更新する。result.positionを更新する。
    TransformKey EvaluateTransform(const AttackDefinition& attack, float frame)
    {
        if (attack.transformKeys.empty()) return {};
        if (frame <= attack.transformKeys.front().frame) return attack.transformKeys.front();
        if (frame >= attack.transformKeys.back().frame) return attack.transformKeys.back();
        // attack.transformKeysの要素数分を順に処理する。各回で result.frameを更新する。result.positionを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 1; i < attack.transformKeys.size(); ++i)
        {
            const TransformKey& b = attack.transformKeys[i];

            if (frame > b.frame) continue;
            const TransformKey& a = attack.transformKeys[i - 1];
            // t は tを保持し、Lerp に渡すときに使う。
            const float t = (frame - a.frame) / static_cast<float>(std::max(1, b.frame - a.frame));
            // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
            TransformKey result; result.frame = static_cast<int>(frame);
            result.position = Lerp(a.position, b.position, t);
            result.rotationDegrees = Lerp(a.rotationDegrees, b.rotationDegrees, t);
            result.scale = Lerp(a.scale, b.scale, t);
            return result;
        }

        return attack.transformKeys.back();
    }

    // EvaluateHitboxを処理する。
    HitboxKey EvaluateHitbox(const AttackDefinition& attack, float frame)
    {
        return EvaluateKeys(attack.hitboxKeys, frame, [](const HitboxKey& key) { return key.frame; });
    }

    // totalを更新する。
    int PhaseFrames(const AttackDefinition& attack)
    {
        // total は totalを保持し、処理結果として呼び出し元へ返す。
        int total = 0;

        // attack.phasesの要素数分を順に処理する。各回で totalを更新する。
        for (const Phase& phase : attack.phases) total += phase.frames;
        return total;
    }

    // state.hurtboxを更新する。state.attackBoxを更新する。
    FrameState EvaluateFrame(const AttackDefinition& attack, float frame)
    {
        // state は stateを保持し、処理結果として呼び出し元へ返す。
        FrameState state;
        state.hurtbox = attack.defaultHurtbox;

        if (frame < 0) return state;
        // start は 開始を保持し、条件を満たすか判定するために使う。
        int start = 0;

        // attack.phasesの要素数分を順に処理する。各回で state.hurtboxを更新する。state.attackBoxを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < attack.phases.size(); ++i)
        {
            const Phase& phase = attack.phases[i];
            // local は localを保持し、条件を満たすか判定するために使う。
            const int local = static_cast<int>(frame) - start;

            if (local < 0 || start >= attack.totalFrames) break;
            state.hurtbox = phase.hurtbox;
            state.attackBox = phase.attackBox;

            // phase.keysの要素数分を順に処理する。各回で state.hurtboxを更新する。state.attackBoxを更新する。
            for (const FrameKey& key : phase.keys)
            {
                if (key.frame > local || key.frame >= phase.frames) break;
                state.hurtbox = key.hurtbox;
                state.attackBox = key.attackBox;
            }

            if (local < phase.frames && frame < attack.totalFrames)
            {
                state.phaseIndex = static_cast<int>(i);
                state.hasAttackBox = phase.hasAttackBox;
                state.invincible = phase.type == PhaseType::Invincible;
                return state;
            }

            start += phase.frames;
        }

        state.attackBox = {};
        return state;
    }

    // attack.totalFramesを更新する。開始を更新する。
    void ResizeTimeline(AttackDefinition& attack, int frames)
    {
        attack.totalFrames = std::max(1, frames);
        // start は 開始を保持し、条件を満たすか判定するために使う。
        int start = 0;
        // end は begin から取得した 終了。後続処理を続けられるか判定するために使う。
        auto end = attack.phases.begin();

        // 条件 (end != attack.phases.end() && end->frames <= attack.totalFrames - start) を満たす間繰り返す。各回で 開始を更新する。
        while (end != attack.phases.end() && end->frames <= attack.totalFrames - start)
        {
            start += end->frames;
            ++end;
        }

        attack.phases.erase(end, attack.phases.end());
    }

    // Warningsを保存する。
    std::vector<std::string> SaveWarnings(const AttackDefinition& attack)
    {
        // warnings は warningsを保持し、処理結果として呼び出し元へ返す。
        std::vector<std::string> warnings;
        // active は 有効のフラグ。条件分岐の切り替えに使う。 startupOrRecovery は startupOrRecoveryのフラグ。条件分岐の切り替えに使う。 invincible は invincibleのフラグ。条件分岐の切り替えに使う。
        bool active = false, startupOrRecovery = false, invincible = false;

        // attack.phasesの要素数分を順に処理する。各回で 有効を更新する。startupOrRecoveryを更新する。
        // i は iを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (std::size_t i = 0; i < attack.phases.size(); ++i)
        {
            const Phase& phase = attack.phases[i];
            active |= phase.type == PhaseType::Attack;
            startupOrRecovery |= phase.type == PhaseType::Startup || phase.type == PhaseType::Recovery;
            invincible |= phase.type == PhaseType::Invincible;

            if (phase.type == PhaseType::Attack && !phase.hasAttackBox)
                warnings.push_back(u8"攻撃区間 " + std::to_string(i + 1) + u8" に専用ヒットボックスがありません。");
        }

        if (attack.dataType == DataType::Attack && !active) warnings.push_back(u8"攻撃データがありません。");
        if ((attack.dataType == DataType::Movement || attack.dataType == DataType::Guard) && !startupOrRecovery)
            warnings.push_back(u8"発生・後隙のどちらもありません。");
        if (attack.dataType == DataType::Invincible && !invincible) warnings.push_back(u8"無敵データがありません。");
        return warnings;
    }

    // BoxesOverlap の条件を判定して結果を返す。
    bool BoxesOverlap(const HitboxKey& a, const Vec3& positionA, float yawA,
        const HitboxKey& b, const Vec3& positionB, float yawB)
    {
        // ca は cos から取得した ca。fabs に渡すときに使う。 sa は sin から取得した sa。fabs に渡すときに使う。 cb は cos から取得した cb。fabs に渡すときに使う。 sb は sin から取得した sb。fabs に渡すときに使う。
        const float ca = std::cos(yawA), sa = std::sin(yawA), cb = std::cos(yawB), sb = std::sin(yawB);
        // delta は 差分を保持し、条件を満たすか判定するために使う。
        const Vec3 delta = { positionB.x + cb * b.center.x + sb * b.center.z - positionA.x - ca * a.center.x - sa * a.center.z,
            positionB.y + b.center.y - positionA.y - a.center.y,
            positionB.z - sb * b.center.x + cb * b.center.z - positionA.z + sa * a.center.x - ca * a.center.z };
        if (std::fabs(delta.y) > a.size.y + b.size.y) return false;
        const Vec3 axes[] = { {ca, 0, -sa}, {sa, 0, ca}, {cb, 0, -sb}, {sb, 0, cb} };

        // axesの要素数分を順に処理する。
        for (const Vec3& axis : axes)
        {
            // ra は raを保持し、条件を満たすか判定するために使う。
            const float ra = a.size.x * std::fabs(axis.x * ca - axis.z * sa) + a.size.z * std::fabs(axis.x * sa + axis.z * ca);
            // rb は rbを保持し、条件を満たすか判定するために使う。
            const float rb = b.size.x * std::fabs(axis.x * cb - axis.z * sb) + b.size.z * std::fabs(axis.x * sb + axis.z * cb);

            if (std::fabs(delta.x * axis.x + delta.z * axis.z) > ra + rb) return false;
        }

        return true;
    }
}
