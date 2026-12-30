#pragma once
#include <string>

#include "core/Types.hpp"

namespace wb {

struct RaceDef {
    std::string key = "human", name = "Người";
    float hp = 100, attack = 10, speed = 2.4f;     // speed: ô/giây
    float birth = 1.0f;                            // hệ số sinh sản
    float woodMul = 1.0f, mineMul = 1.0f;          // hiệu suất chặt gỗ / đào khoáng
    float buildMul = 1.0f, durability = 1.0f;      // tốc độ xây / độ bền công trình
    float intel = 0.7f, research = 1.0f;           // thông minh (pathfinding, ra quyết định) / tốc độ nghiên cứu
    float lifespan = 70;                           // tuổi thọ (năm)
    bool heatResist = false;                       // chịu Sa mạc / Đá lửa
    bool plantsTrees = false;                      // tự trồng cây ở Rừng nhiệt đới
    std::array<float, B_COUNT> biomeBirth{{0, 1, 0.5f, 0.8f, 0.9f, 0.9f, 0.6f}};
    std::array<float, RACE_COUNT> affinity{{0, 0, 0, 0}};  // quan hệ nền với từng tộc (-30..30)
    RGB color{255, 255, 255};
};

struct GovDef {
    std::string key = "tribal", name = "Thần quyền / Bộ lạc", title = "Bộ lạc";
    float soldierRatio = 0.1f;   // tỉ lệ lính mong muốn
    float recruit = 1.0f;        // tốc độ tuyển lính
    float tax = 1.0f;            // thuế (vàng)
    float stability = 60;        // ổn định nền
    float trade = 1.0f;          // hệ số giao thương
    float research = 1.0f;       // hệ số nghiên cứu
    float mineHigh = 1.0f;       // hệ số khai thác Titanium / Kim cương
    float civilWar = 0.0f;       // nguy cơ ly khai
    float healAura = 0.0f;       // hồi máu + sĩ khí quanh công trình tôn giáo
    int electionYears = 0;       // chu kỳ bầu cử (0 = không)
};

enum class BuildingCategory : uint8_t {
    None = 0,
    Housing,
    Production,
    Storage,
    Academic,
    Religion,
    Military,
    Administration
};

const char* buildingCategoryName(BuildingCategory category);
bool parseBuildingCategory(const std::string& name, BuildingCategory& category);

struct BuildingDef {
    uint8_t id = 0;
    std::string key, name;
    BuildingCategory category = BuildingCategory::None;
    std::array<int, R_COUNT> cost{{0, 0, 0, 0, 0, 0, 0, 0}};  // theo chỉ số Res
    float work = 6;          // công lao động để hoàn thành (giây-thợ)
    int workerCapacity = 10; // số cư dân tối đa có thể làm việc tại công trình
    int housing = 0;         // sức chứa dân
    int claim = 4;           // bán kính lãnh thổ
    float claimStr = 1;      // sức mạnh chiếm lãnh thổ
    int minEra = 0;
    int gov = -1;            // -1: chung, còn lại: chỉ chế độ này
    int minPop = 0;          // dân tối thiểu để xây
    int perPop = 0;          // 1 công trình / perPop dân (0: không dùng)
    int maxN = 0;            // giới hạn cứng (0 = không giới hạn)
    float hp = 100;
    float food = 0;          // lương thực/giây
    float research = 0;      // điểm nghiên cứu/giây
    float stab = 0;          // cộng ổn định
    float craft = 0;         // tốc độ chế tạo vũ khí
    float trade = 0;         // hệ số thương mại
    float heal = 0;          // bán kính hồi máu (hiệu ứng tôn giáo)
    float defense = 0;       // sát thương/giây lên kẻ địch trong tầm
    float train = 0;         // tốc độ huấn luyện lính
    float navalTraining = 0; // năng lực huấn luyện / đóng tàu
    bool dropoff = false;    // kho nhận tài nguyên
    bool harbor = false;     // cần ven biển, cho phép thương thuyền
    bool market = false;     // cho phép giao thương
    int score = 40;          // độ ưu tiên của AI khi xây
};

struct EraDef {
    std::string name;
    float points = 0;        // điểm nghiên cứu cần
    int materialCost = 0;    // vật liệu của kỷ nguyên đó bị tiêu hao
    float needRate = 0;      // tốc độ nghiên cứu từ CÔNG TRÌNH tối thiểu
    float attack = 1;        // hệ số sát thương vũ khí
    float defense = 1;       // hệ số giáp
    uint8_t material = R_WOOD;
};

struct Config {
    int mapSize = 256;
    int ticksPerSecond = 20;
    float yearSeconds = 12.0f;                 // 1 năm game = 12 giây thực ở tốc độ 1x
    std::array<RaceDef, RACE_COUNT> races;
    std::array<GovDef, GOV_COUNT> govs;
    std::array<BuildingDef, BLD_COUNT> blds;
    std::array<EraDef, kEraCount> eras;
    std::array<int, R_COUNT> gatherEra{{0, 0, 1, 3, 2, 4, 3, 5}};  // kỷ nguyên tối thiểu để khai thác từng tài nguyên

    static Config defaults();
    bool loadFile(const std::string& path);    // ghi đè từ JSON (trường thiếu giữ mặc định)
    bool saveFile(const std::string& path) const;
};

extern const char* kResNames[R_COUNT];
extern const char* kBiomeNames[B_COUNT];

}  // namespace wb
