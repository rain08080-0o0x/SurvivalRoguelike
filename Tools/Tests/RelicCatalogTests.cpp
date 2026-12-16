#include "../../NarakuGame/Source/NarakuRelicCatalog.h"
#include <cassert>

int main()
{
    auto catalog = NarakuRelics::Defaults();
    assert(NarakuRelics::Read(NarakuRelics::AssetPath, catalog));

    for (std::size_t depth = 0; depth < 5; ++depth)
    {
        for (const bool high : {false, true})
        {
            int total = 0;
            for (const auto& entry : catalog)
                if (entry.highGrade == high) total += entry.depthWeights[depth];

            std::array<int, 8> observed{};
            for (int sample = 1; sample <= total; ++sample)
            {
                const auto& selected = NarakuRelics::Select(catalog, high, depth, [=](int lo, int hi) {
                    assert(lo == 1 && hi == total);
                    return sample;
                });
                assert(selected.highGrade == high);
                assert(NarakuRelics::Find(catalog, NarakuRelics::SavedName(selected)) == &selected);
                ++observed[static_cast<std::size_t>(&selected - catalog.data())];
            }
            for (std::size_t i = 0; i < catalog.size(); ++i)
                assert(observed[i] == (catalog[i].highGrade == high ? catalog[i].depthWeights[depth] : 0));
        }
    }

    using NarakuRelics::Use;
    const auto defaults = NarakuRelics::Defaults();
    assert(NarakuRelics::Find(defaults, "relic:old_clasp")->use == Use::Armament);
    assert(NarakuRelics::Find(defaults, "relic:blackened_shard")->use == Use::Armor);
    assert(NarakuRelics::Find(defaults, "relic:silent_bell")->use == Use::Mental);
    assert(NarakuRelics::Find(catalog, "relic:not-present") == nullptr);
    for (auto& entry : catalog)
        if (entry.highGrade) entry.depthWeights[0] = 0;
    assert(!NarakuRelics::Validate(catalog));
}
