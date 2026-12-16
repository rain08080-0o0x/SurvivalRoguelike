#pragma once

#include <array>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdio>

namespace NarakuRelics
{
    enum class Use { Sell, Armament, Armor, Mental };
    struct Entry
    {
        const char* id;
        const char* name;
        bool highGrade;
        int weight;
        int value;
        std::array<int, 5> depthWeights;
        Use use = Use::Sell;
        int materialCount = 1;
        int fee = 0;
    };
    using Catalog = std::array<Entry, 8>;
    constexpr const wchar_t* AssetPath = L"Assets/Naraku/relic_catalog.cfg";

    // IDはセーブと設定ファイルで参照する。表示名と価格はアイテムの分類とは別に扱う。
    inline Catalog Defaults()
    {
        return {{
            {"rusted_ring", u8"錆びた輪", false, 2, 6, {{6,4,3,2,1}}},
            {"chipped_gear", u8"欠けた歯車", false, 3, 10, {{3,4,4,3,2}}},
            {"old_clasp", u8"古びた留め具", false, 3, 8, {{4,5,4,3,2}}, Use::Armament, 2, 30},
            {"silent_bell", u8"音のしない鈴", false, 2, 12, {{1,3,4,5,5}}, Use::Mental, 1, 6},
            {"blackened_shard", u8"黒ずんだ皿片", true, 9, 38, {{4,5,6,5,4}}, Use::Armor, 2, 45},
            {"cracked_glass", u8"ひび入り硝子", true, 5, 48, {{4,4,4,4,4}}},
            {"bent_key", u8"曲がった鍵片", true, 4, 65, {{1,2,3,5,7}}},
            {"dull_tube", u8"くすんだ小筒", false, 4, 15, {{2,2,2,3,4}}},
        }};
    }

    inline bool Validate(const Catalog& catalog)
    {
        std::array<int, 5> totals[2]{};

        for (const auto& entry : catalog)
        {
            if (entry.weight < 1 || entry.weight > 100 || entry.value < 0 || entry.value > 100000 ||
                entry.materialCount < 1 || entry.materialCount > 99 || entry.fee < 0 || entry.fee > 100000 ||
                static_cast<int>(entry.use) < 0 || static_cast<int>(entry.use) > 3) return false;
            for (std::size_t depth = 0; depth < entry.depthWeights.size(); ++depth)
            {
                const int weight = entry.depthWeights[depth];

                if (weight < 0 || weight > 100) return false;
                totals[entry.highGrade][depth] += weight;
            }
        }

        for (const auto& category : totals)
            for (int weight : category)
                if (weight == 0) return false;
        return true;
    }

    // 設定は全件を検証してから置き換える。不正な行で現在の値が部分更新されることはない。
    inline bool Read(const std::wstring& path, Catalog& catalog)
    {
        std::ifstream input(path.c_str());
        Catalog parsed = Defaults();

        for (auto& entry : parsed)
        {
            std::string id;
            int use = 0;

            if (!(input >> id >> entry.weight >> entry.value >> use >> entry.materialCount >> entry.fee) ||
                id != entry.id || use < 0 || use > 3) return false;
            entry.use = static_cast<Use>(use);

            for (int& weight : entry.depthWeights)
                if (!(input >> weight)) return false;
        }

        std::string extra;

        if (input >> extra || !input.eof() || !Validate(parsed)) return false;
        catalog = parsed;
        return true;
    }

    const Catalog& GameCatalog();

    inline std::string SavedName(const Entry& entry) { return std::string("relic:") + entry.id; }
    inline const Entry* Find(const Catalog& catalog, const std::string& name)
    {
        if (name.compare(0, 6, "relic:") != 0) return nullptr;
        for (const auto& entry : catalog)
            if (name.compare(6, std::string::npos, entry.id) == 0) return &entry;
        return nullptr;
    }

    // 既存の換金分類が選ばれた後に、同じ分類の中で深度別の重みを使う。
    template<class Roll>
    const Entry& Select(const Catalog& catalog, bool high, std::size_t depth, Roll roll)
    {
        int total = 0;

        for (const auto& entry : catalog)
            if (entry.highGrade == high) total += entry.depthWeights[depth];
        int selected = roll(1, total);

        for (const auto& entry : catalog)
        {
            if (entry.highGrade != high) continue;
            selected -= entry.depthWeights[depth];

            if (selected <= 0) return entry;
        }

        return catalog.front();
    }
}
