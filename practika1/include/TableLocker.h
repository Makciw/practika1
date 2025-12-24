#ifndef TABLE_LOCKER_H
#define TABLE_LOCKER_H

#include <filesystem>
#include <fstream>
#include <chrono>
#include <thread>
#include <iostream>

namespace fs = std::filesystem;

class TableLocker {
private:
    std::string lock_file_path;
    bool is_locked;
    
public:
    TableLocker(const std::string& path) : lock_file_path(path), is_locked(false) {}
    
    bool acquireLock(int timeout_ms = 5000) {
        auto start = std::chrono::steady_clock::now();
        
        while (true) {
            if (!fs::exists(lock_file_path)) {
                std::ofstream lock_file(lock_file_path);
                if (lock_file.is_open()) {
                    lock_file << "locked\n";
                    lock_file.close();
                    is_locked = true;
                    std::cout << "Таблица заблокирована: " << lock_file_path << std::endl;
                    return true;
                }
            }
            
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start);
            
            if (elapsed.count() > timeout_ms) {
                std::cerr << "Таймаут блокировки таблицы: " << lock_file_path << std::endl;
                return false;
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    
    void releaseLock() {
        if (is_locked && fs::exists(lock_file_path)) {
            try {
                fs::remove(lock_file_path);
                is_locked = false;
                std::cout << "Таблица разблокирована: " << lock_file_path << std::endl;
            } catch (const std::exception& e) {
                std::cerr << "Ошибка при разблокировке таблицы: " << e.what() << std::endl;
            }
        }
    }
    
    bool isLocked() const {
        return fs::exists(lock_file_path);
    }
    
    ~TableLocker() {
        releaseLock();
    }
};

#endif