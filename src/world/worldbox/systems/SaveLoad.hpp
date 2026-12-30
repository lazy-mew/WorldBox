#pragma once
#include <iosfwd>
#include <string>

#include "systems/Sim.hpp"

namespace wb {
// Ghi / đọc toàn bộ thế giới qua stream (file, bộ nhớ...). readSim chỉ thay đổi `s` khi đọc thành công.
bool writeSim(const Sim& s, std::ostream& out);
bool readSim(Sim& s, std::istream& in);
// Tiện ích lưu / tải trực tiếp ra file.
bool saveGame(const Sim& s, const std::string& path);
bool loadGame(Sim& s, const std::string& path);
}
