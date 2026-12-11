#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdio>

class Config {
public:
    explicit Config(const char* filePath) {
        if (filePath) m_path = filePath;
        Load();
    }

    bool Load() {
        if (m_path.empty()) return false;
        std::ifstream file(m_path);
        if (!file.is_open()) return false;

        std::string line;
        std::string currentSection = "General";
        while (std::getline(file, line)) {
            Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;

            if (line.front() == '[' && line.back() == ']') {
                currentSection = line.substr(1, line.size() - 2);
                Trim(currentSection);
                continue;
            }

            auto eqPos = line.find('=');
            if (eqPos == std::string::npos) continue;

            std::string key = line.substr(0, eqPos);
            std::string val = line.substr(eqPos + 1);

            // Strip inline comments
            auto commentPos = val.find_first_of(";#");
            if (commentPos != std::string::npos) {
                val = val.substr(0, commentPos);
            }

            Trim(key);
            Trim(val);
            if (!key.empty()) {
                m_values[MakeKey(currentSection, key)] = val;
            }
        }
        m_loaded = true;
        return true;
    }

    bool Save() const {
        if (m_path.empty()) return false;
        std::ofstream file(m_path);
        if (!file.is_open()) return false;

        std::unordered_map<std::string, std::vector<std::pair<std::string, std::string>>> grouped;
        for (const auto& kv : m_values) {
            auto sep = kv.first.find("::");
            std::string sec = (sep == std::string::npos) ? "General" : kv.first.substr(0, sep);
            std::string key = (sep == std::string::npos) ? kv.first : kv.first.substr(sep + 2);
            grouped[sec].emplace_back(key, kv.second);
        }

        for (const auto& sec : grouped) {
            file << "[" << sec.first << "]\n";
            for (const auto& item : sec.second) {
                file << item.first << " = " << item.second << "\n";
            }
            file << "\n";
        }
        return true;
    }

    int GetInt(const char* section, const char* key, int defVal) {
        std::string k = MakeKey(section, key);
        auto it = m_values.find(k);
        if (it == m_values.end()) {
            m_values[k] = std::to_string(defVal);
            return defVal;
        }
        try {
            return std::stoi(it->second);
        } catch (...) {
            return defVal;
        }
    }

    float GetFloat(const char* section, const char* key, float defVal) {
        std::string k = MakeKey(section, key);
        auto it = m_values.find(k);
        if (it == m_values.end()) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.3f", defVal);
            m_values[k] = buf;
            return defVal;
        }
        try {
            return std::stof(it->second);
        } catch (...) {
            return defVal;
        }
    }

    bool GetBool(const char* section, const char* key, bool defVal) {
        std::string k = MakeKey(section, key);
        auto it = m_values.find(k);
        if (it == m_values.end()) {
            m_values[k] = defVal ? "1" : "0";
            return defVal;
        }
        std::string v = it->second;
        std::transform(v.begin(), v.end(), v.begin(), ::tolower);
        return (v == "1" || v == "true" || v == "yes" || v == "on");
    }

    bool IsLoaded() const { return m_loaded; }

private:
    std::string m_path;
    std::unordered_map<std::string, std::string> m_values;
    bool m_loaded = false;

    static std::string MakeKey(const std::string& sec, const std::string& key) {
        return sec + "::" + key;
    }

    static void Trim(std::string& s) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    }
};
