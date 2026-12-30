#pragma once
// Nhân khẩu và xã hội: sinh sản theo cộng đồng, thời hoàng kim, dịch bệnh, giao lưu tri thức,
// lập thuộc địa, và tộc du mục xuất hiện lại để thế giới không bao giờ trống.
#include <cstdint>

namespace wb {
struct Sim;
struct Civ;
namespace life {
void update(Sim& s, float dt);                       // gọi mỗi tick, tự chia nhịp 1 giây / 1 năm
void onWarDeclared(Sim& s, int a, int b);            // đặt thời gian tập kết quân
}  // namespace life
}  // namespace wb
