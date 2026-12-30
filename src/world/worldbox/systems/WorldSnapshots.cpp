#include "systems/WorldSnapshots.hpp"

#include <sstream>

#include "systems/SaveLoad.hpp"

namespace wb {

bool WorldSnapshots::store(int slot, const Sim& s) {
    std::ostringstream o(std::ios::binary);
    if (!writeSim(s, o)) return false;
    blob_[slot] = o.str();
    Info& in = info_[slot];
    in.used = true; in.year = s.year(); in.pop = s.totalPop(); in.civs = s.aliveCivs();
    in.size = s.map.w; in.seed = s.seed; in.bytes = blob_[slot].size();
    return true;
}

bool WorldSnapshots::save(int slot, const Sim& s) {
    return slot >= 1 && slot <= kSlots && store(slot, s);
}

bool WorldSnapshots::load(int slot, Sim& s) {
    if (!has(slot)) return false;
    std::string data = blob_[slot];                 // sao chép: ô 0 có thể bị ghi đè bên dưới
    if (slot != 0) store(0, s);                     // lưu bản hoàn tác trước khi mở
    std::istringstream in(data, std::ios::binary);
    return readSim(s, in);
}

void WorldSnapshots::clear() {
    for (auto& b : blob_) b.clear();
    for (auto& i : info_) i = Info{};
}

}  // namespace wb
