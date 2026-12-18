# Agent runtime

Module C++17 này triển khai phần học tăng cường (reinforcement learning) của dự án mà không phụ thuộc vào rendering. Game cung cấp một implementation `WorldState` chỉ đọc và drain `AgentSystem::actionBus()` sau mỗi AI tick; game áp dụng các lệnh đó vào các system của riêng nó. Cụ thể, lệnh `Spawn` tạo ra một cư dân được điều khiển và mọi thay đổi thế giới về sau đều là lệnh chứ không phải chỉnh sửa bản đồ trực tiếp.
HUD có thể truy vấn `status(id)` hoặc `statuses()` để lấy tiến độ nhiệm vụ, số lần chết, số episode và tỷ lệ khám phá của DQN.

Tạo một `SpawnRequest` với ô spawn, chủng tộc, chỉ số cơ bản và một `TaskSpec`, sau đó gọi `AgentSystem::spawnAgent`. Các loại nhiệm vụ được hỗ trợ là `become_king`, `destroy_civilization`, `explore_region`, `survive`, và `gather_resources`. ID nền văn minh, tọa độ thế giới, và các dữ kiện về khám phá/tài nguyên được cung cấp bởi world adapter của host.

`AgentConfig::fromJson` chấp nhận một giá trị JSON (ví dụ `nlohmann::json`) và đọc các trường `brain_type`, `learning_rate`, `gamma`, `epsilon_start`, `epsilon_minimum`, `epsilon_decay`, `replay_capacity`, `batch_size`, `hidden_size`, `train_every_steps`, `target_update_interval`, `respawn_delay_ticks`, `save_every_episodes`, `random_seed`, và `experience_directory`. Bản thân runtime chỉ phụ thuộc vào thư viện chuẩn C++.
Các file kinh nghiệm chứa model DQN và replay buffer riêng của từng agent ở dạng nhị phân. Hãy truyền một `persistentId` đã tồn tại khi tạo controller sau khi game tải lại để khôi phục bộ nhớ đó.
File lưu nhị phân lưu trạng thái brain; file lưu DQN còn giữ thêm các tham số mạng và replay buffer riêng của từng agent.

Build và chạy các test chuyên biệt bằng CMake từ thư mục này. Một dự án game cha cũng có thể include thư mục này bằng `add_subdirectory`.


