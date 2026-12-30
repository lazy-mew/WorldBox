# WorldBox

Dự án gồm mô phỏng thế giới C++17, ứng dụng SFML/ImGui và runtime agent học tăng cường.
Mô phỏng world vẫn điều khiển cư dân thông thường bằng FSM hiện có; các agent RL được
tạo riêng từ HUD và dùng các hành động world hiện có.

Mục đích : Tạo game sáng tạo thế giới và quan sát agent học bằng thuật toán RL cơ bản 

## Build trên Windows

Cần CMake 3.16+, trình biên dịch C++17 và SFML 2.6 (hoặc bật tùy chọn FetchContent mặc định).

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Nếu không có SFML, `worldbox_sim` và test runtime agent vẫn có thể build; ứng dụng đồ họa
được bỏ qua. Assets trong `src/assets/` được copy cạnh executable.

## Ảnh minh họa

![Ảnh 1](image01.png)
![Ảnh 2](image02.png)
![Ảnh 3](image03.png)

## Chạy

- Mở `./build/src/world/worldbox.exe` (đường dẫn có thể khác theo generator).
- Tạo agent RL trong panel **Thả sinh vật**. Agent cần một nền văn minh cùng chủng tộc đã
  hình thành; nhiệm vụ mặc định là khám phá khu vực.
- Dân cư không gắn RL tiếp tục dùng FSM, kinh tế và các system hiện có.
- Mô phỏng headless: `worldbox_sim --seed 1 --years 300`; kiểm tra save/load và quyền năng:
  `worldbox_sim --selftest`.
- Khi mở game, chọn kiểu bản đồ (Đại địa, Đảo tròn, Tứ cực, Quần đảo, Vành khuyên hoặc
  Song lục địa), kích thước, seed và số cư dân khởi đầu riêng cho từng tộc trước khi vào
  thế giới. Các lựa chọn này cũng có trong bảng **Hệ thống** khi tạo thế giới mới.

Kinh nghiệm DQN được lưu riêng trong thư mục `agent_experience/` cạnh thư mục assets được
copy khi build. Save game WBX1/WBX2 cũ vẫn được đọc; save mới dùng WBX3 để lưu đồng thời
liên kết controller và hệ thống động vật.


## Dự án vấn đang được phát triển, nhiều tính năng chưa được hoàn thiện!!
