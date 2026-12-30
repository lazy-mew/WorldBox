//ExperienceStore là lớp I/O an toàn: mỗi agent một file agent_<id>.bin, ghi atomic qua 
//.tmp + rename, có magic riêng, validate ID, tự tạo thư mục.
#pragma once

#include "agent/brain/IBrain.hpp"
#include "agent/core/AgentId.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace worldbox::agent {

class ExperienceStore {
public:
    explicit ExperienceStore(std::filesystem::path directory)
        : directory_(std::move(directory)) {
        if (directory_.empty()) {
            throw std::invalid_argument("experience directory must not be empty");
        }
    }

    bool load(AgentId id, IBrain& brain) const {
        const auto path = filePath(id);
        std::error_code error;
        const bool exists = std::filesystem::exists(path, error);
        if (error) {
            throw std::runtime_error("cannot inspect agent experience file: " + error.message());
        }
        if (!exists) {
            return false;
        }
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            throw std::runtime_error("cannot open agent experience file: " + path.string());
        }
        char magic[8]{};
        input.read(magic, sizeof(magic));
        if (!input || std::string(magic, sizeof(magic)) != "WBAGENT1") {
            throw std::runtime_error("invalid agent experience file: " + path.string());
        }
        try {
            brain.load(input);
        } catch (const IncompatibleExperienceError&) {
            // Kinh nghiệm cũ học với cấu trúc quan sát khác: giữ lại bản sao và cho agent học lại từ đầu.
            input.close();
            auto backup = path;
            backup += ".incompatible";
            std::filesystem::rename(path, backup, error);
            return false;
        }
        return true;
    }

    void save(AgentId id, const IBrain& brain) const {
        std::error_code error;
        std::filesystem::create_directories(directory_, error);
        if (error) {
            throw std::runtime_error("cannot create experience directory: " + error.message());
        }

        const auto path = filePath(id);
        auto temporary = path;
        temporary += ".tmp";
        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            if (!output) {
                throw std::runtime_error("cannot create agent experience file: " +
                                         temporary.string());
            }
            output.write("WBAGENT1", 8);
            brain.save(output);
            output.flush();
            if (!output) {
                throw std::runtime_error("failed to flush agent experience file: " +
                                         temporary.string());
            }
        }
#ifdef _WIN32
        if (!MoveFileExW(temporary.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            throw std::runtime_error("cannot replace agent experience file (Windows error " +
                                     std::to_string(GetLastError()) + ")");
        }
#else
        std::filesystem::rename(temporary, path, error);
        if (error) {
            throw std::runtime_error("cannot replace agent experience file: " + error.message());
        }
#endif
    }

private:
    std::filesystem::path filePath(AgentId id) const {
        if (id == InvalidAgentId) {
            throw std::invalid_argument("invalid agent id for experience storage");
        }
        return directory_ / ("agent_" + std::to_string(id) + ".bin");
    }

    std::filesystem::path directory_;
};

} // namespace worldbox::agent
