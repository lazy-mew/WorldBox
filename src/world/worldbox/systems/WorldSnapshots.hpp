#pragma once
// Lưu thế giới vào bộ nhớ theo ô đánh số 1, 2, 3 để mở lại bất cứ lúc nào (không ghi file).
// Ô 0 là "hoàn tác": tự động lưu thế giới hiện tại ngay trước khi mở một ô khác.
#include <array>
#include <string>

#include "systems/Sim.hpp"

namespace wb {

class WorldSnapshots {
public:
    static constexpr int kSlots = 3;
    struct Info { bool used = false; int year = 0, pop = 0, civs = 0, size = 0; uint64_t seed = 0; size_t bytes = 0; };

    bool save(int slot, const Sim& s);          // slot 1..kSlots
    bool load(int slot, Sim& s);                // slot 0..kSlots; slot 1..3 sẽ tự lưu hiện trạng vào ô hoàn tác
    bool undo(Sim& s) { return load(0, s); }
    bool has(int slot) const { return valid(slot) && info_[slot].used; }
    const Info& info(int slot) const { return info_[valid(slot) ? slot : 0]; }
    void clear();

private:
    static bool valid(int slot) { return slot >= 0 && slot <= kSlots; }
    bool store(int slot, const Sim& s);
    std::array<std::string, kSlots + 1> blob_;
    std::array<Info, kSlots + 1> info_;
};

}  // namespace wb
