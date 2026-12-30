#pragma once
// Hệ dòng hải lưu: trường vận tốc không nén (từ hàm dòng ψ) tạo các xoáy nước lớn trên đại dương.
// Tàu thuyền đi xuôi dòng thì nhanh hơn, đi ngược dòng thì bị cản lại.
#include <cstdint>

namespace wb {

struct Flow { float x = 0, y = 0; };

class OceanCurrents {
public:
    void init(uint64_t seed, int mapW, int mapH);
    // Vận tốc dòng chảy tại (x, y) ở thời điểm t. Độ lớn trong [0, 1] (1 = dòng mạnh nhất).
    Flow flow(float x, float y, double t) const;
    // Hệ số tốc độ của tàu khi đang đi theo hướng (dx, dy) (không cần chuẩn hoá): ~0.25 (ngược dòng) .. ~1.8 (xuôi dòng).
    static float speedFactor(const Flow& f, float dx, float dy);

    bool enabled = true;
    float strength = 1.0f;   // hệ số nhân độ mạnh toàn cục

private:
    static constexpr int kTerms = 4;
    float amp_[kTerms] = {}, kx_[kTerms] = {}, ky_[kTerms] = {}, px_[kTerms] = {}, py_[kTerms] = {}, drift_[kTerms] = {};
    float norm_ = 1.0f;
    int w_ = 1, h_ = 1;
    Flow raw(float x, float y, double t) const;
};

}  // namespace wb
