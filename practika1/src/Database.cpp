#include "../include/Database.h"
#include "../include/TableLocker.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include <sstream>
#include <algorithm>

using json = nlohmann::json;
namespace fs = std::filesystem;

ExpressionNode::ExpressionNode(ExpressionType t) : type(t), left(nullptr), right(nullptr) {}

ExpressionNode::~ExpressionNode() {
    delete left;
    delete right;
}

int DatabaseTable::getNextPrimaryKey() {
    current_pk++;
    
    std::ofstream pk_file(pk_sequence_file);
    if (pk_file.is_open()) {
        pk_file << current_pk;
        pk_file.close();
    } else {
        std::cerr << "Ошибка: не удалось обновить первичный ключ в файле " << pk_sequence_file << std::endl;
    }
    
    return current_pk;
}

bool DatabaseTable::isLocked() const {
    TableLocker locker(lock_file_path);
    return locker.isLocked();
}

bool DatabaseTable::lock() {
    TableLocker locker(lock_file_path);
    return locker.acquireLock();
}

void DatabaseTable::unlock() {
    TableLocker locker(lock_file_path);
    locker.releaseLock();
}

int DatabaseTable::getColumnIndex(const std::string& column_name) const {
    for (size_t i = 0; i < columns.size(); ++i) {
        if (columns[i] == column_name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

Vector parseCSVLine(const std::string& line) {
    Vector fields;
    std::string current_field;
    bool inside_quotes = false;
    char quote_char = 0;
    
    for (size_t i = 0; i < line.size(); ++i) {
        char current_char = line[i];
        
        if (inside_quotes) {
            if (current_char == quote_char) {
                if (i + 1 < line.size() && line[i + 1] == quote_char) {
                    current_field.push_back(quote_char);
                    ++i;
                } else {
                    inside_quotes = false;
                }
            } else {
                current_field.push_back(current_char);
            }
        } else {
            if (current_char == '\'' || current_char == '"') {
                inside_quotes = true;
                quote_char = current_char;
            } 
            else if (current_char == ',') {
                fields.push_back(current_field);
                current_field.clear();
            } 
            else {
                current_field.push_back(current_char);
            }
        }
    }
    
    fields.push_back(current_field);
    return fields;
}

std::string escapeCSVField(const std::string& field) {
    bool needs_quotes = false;
    
    if (field.empty() || field.find_first_not_of(' ') == std::string::npos) {
        needs_quotes = true;
    }
    else if (field.find(',') != std::string::npos ||
             field.find('"') != std::string::npos ||
             field.find('\'') != std::string::npos ||
             field.find('\n') != std::string::npos ||
             field.find('\r') != std::string::npos) {
        needs_quotes = true;
    }
    else if (field.front() == ' ' || field.back() == ' ') {
        needs_quotes = true;
    }
    
    if (needs_quotes) {
        std::string result;
        result.reserve(field.length() + 2);
        
        result.push_back('"');
        for (char c : field) {
            if (c == '"') {
                result.push_back('"');
                result.push_back('"');
            } else {
                result.push_back(c);
            }
        }
        result.push_back('"');
        
        return result;
    }
    
    return field;
}

void appendRowToCSV(const std::string& filename, const Vector& row) {
    fs::create_directories(fs::path(filename).parent_path());
    std::ofstream file(filename, std::ios::app);
    
    if (!file.is_open()) {
        std::cerr << "Ошибка: не удалось открыть файл " << filename << " для записи\n";
        return;
    }
    
    for (size_t i = 0; i < row.size(); ++i) {
        const std::string& value = row[i];
        
        std::string trimmed_value = value;
        if (!value.empty()) {
            size_t start = value.find_first_not_of(' ');
            size_t end = value.find_last_not_of(' ');
            if (start != std::string::npos && end != std::string::npos) {
                trimmed_value = value.substr(start, end - start + 1);
            }
        }
        
        file << escapeCSVField(trimmed_value);
        
        if (i + 1 < row.size()) {
            file << ",";
        }
    }
    file << "\n";
    file.close();
}

CSVReader::CSVReader(const std::string& filename) : is_valid(false) {
    file_stream.open(filename);
    if (!file_stream.is_open()) {
        is_valid = false;
        return;
    }
    
    getline(file_stream, header_line);
    is_valid = true;
}

bool CSVReader::readNextRow(Vector& output_row) {
    if (!is_valid) return false;
    
    std::string line;
    while (getline(file_stream, line)) {
        if (line.empty()) continue;
        output_row = parseCSVLine(line);
        return true;
    }
    return false;
}

bool CSVReader::isValid() const { 
    return is_valid; 
}

std::string DatabaseTable::getOrCreateDataFile() {
    if (data_files.empty()) {
        std::string first_file = directory_path + "/1.csv";
        std::ofstream output_file(first_file);
        
        if (!output_file.is_open()) {
            std::cerr << "Ошибка: не удалось создать файл " << first_file << std::endl;
            return "";
        }
        
        for (size_t i = 0; i < columns.size(); ++i) {
            output_file << columns[i];
            if (i + 1 < columns.size()) {
                output_file << ",";
            }
        }
        output_file << "\n";
        output_file.close();
        
        data_files.push_back(first_file);
        return first_file;
    }
    
    std::string last_file = data_files[data_files.size() - 1];
    
    std::ifstream input_file(last_file);
    if (!input_file.is_open()) {
        std::cerr << "Ошибка: не удалось открыть файл " << last_file << std::endl;
        return last_file;
    }
    
    std::string line;
    int row_count = 0;
    bool is_first_line = true;
    
    while (getline(input_file, line)) {
        if (is_first_line) {
            is_first_line = false;
            continue;
        }
        if (!line.empty()) {
            row_count++;
        }
    }
    input_file.close();
    
    if (row_count >= max_rows_per_file) {
        int next_file_number = 1;
        try {
            std::string filename_stem = fs::path(last_file).stem().string();
            next_file_number = std::stoi(filename_stem) + 1;
        } catch (...) {
            next_file_number = static_cast<int>(data_files.size() + 1);
        }
        
        std::string new_file = directory_path + "/" + std::to_string(next_file_number) + ".csv";
        
        std::ofstream output_file(new_file);
        if (!output_file.is_open()) {
            std::cerr << "Ошибка: не удалось создать новый файл " << new_file << std::endl;
            return last_file;
        }
        
        for (size_t i = 0; i < columns.size(); ++i) {
            output_file << columns[i];
            if (i + 1 < columns.size()) {
                output_file << ",";
            }
        }
        output_file << "\n";
        output_file.close();
        
        data_files.push_back(new_file);
        return new_file;
    }
    
    return last_file;
}

DatabaseSchema DatabaseSchema::loadFromFile(const std::string& filename) {
    std::ifstream schema_file(filename);
    if (!schema_file.is_open()) {
        throw std::runtime_error("Не удалось открыть файл схемы: " + filename);
    }
    
    json schema_json;
    try {
        schema_file >> schema_json;
    } catch (const json::parse_error& e) {
        throw std::runtime_error("Ошибка парсинга JSON: " + std::string(e.what()));
    }
    
    DatabaseSchema schema;
    schema.name = schema_json.value("name", "database");
    schema.max_rows_per_file = schema_json.value("tuples_limit", 1000);
    
    for (auto& [table_name, columns] : schema_json["structure"].items()) {
        DatabaseTable table;
        table.name = table_name;
        table.current_pk = 0;
        
        auto columns_array = columns.get<std::vector<std::string>>();
        for (const auto& col : columns_array) {
            table.columns.push_back(col);
        }
        
        table.max_rows_per_file = schema.max_rows_per_file;
        schema.tables.insert(table_name, table);
    }
    
    return schema;
}

void DatabaseSchema::initializeTables() {
    if (!fs::exists(name)) {
        if (!fs::create_directory(name)) {
            throw std::runtime_error("Не удалось создать директорию схемы: " + name);
        }
        std::cout << "Создана директория схемы: " << name << std::endl;
    }
    
    Vector table_names = tables.keys();
    for (size_t i = 0; i < table_names.size(); ++i) {
        DatabaseTable* table_ptr = tables.find(table_names[i]);
        if (!table_ptr) continue;
        
        DatabaseTable& table = *table_ptr;
        
        std::string pk_column_name = table.name + "_pk";
        
        bool pk_exists = false;
        for (size_t j = 0; j < table.columns.size(); ++j) {
            if (table.columns[j] == pk_column_name) {
                pk_exists = true;
                break;
            }
        }
        
        if (!pk_exists) {
            Vector new_columns;
            new_columns.push_back(pk_column_name);
            for (size_t j = 0; j < table.columns.size(); ++j) {
                new_columns.push_back(table.columns[j]);
            }
            table.columns = new_columns;
            std::cout << "Добавлена колонка первичного ключа: " << pk_column_name 
                      << " в таблицу " << table.name << std::endl;
        }
        
        table.directory_path = name + "/" + table.name;
        table.max_rows_per_file = max_rows_per_file;
        
        if (!fs::exists(table.directory_path)) {
            if (!fs::create_directory(table.directory_path)) {
                std::cerr << "Ошибка: не удалось создать директорию таблицы: " 
                          << table.directory_path << std::endl;
                continue;
            }
            std::cout << "Создана директория таблицы: " << table.directory_path << std::endl;
        }
        
        table.pk_sequence_file = table.directory_path + "/" + table.name + "_pk_sequence";
        
        if (fs::exists(table.pk_sequence_file)) {
            std::ifstream pk_file(table.pk_sequence_file);
            if (pk_file.is_open()) {
                pk_file >> table.current_pk;
                pk_file.close();
                std::cout << "Загружен PK из файла: " << table.pk_sequence_file 
                          << ", текущее значение: " << table.current_pk << std::endl;
            }
        } else {
            table.current_pk = 0;
            std::ofstream new_pk_file(table.pk_sequence_file);
            if (new_pk_file.is_open()) {
                new_pk_file << table.current_pk;
                new_pk_file.close();
                std::cout << "Создан файл PK: " << table.pk_sequence_file 
                          << " со значением: " << table.current_pk << std::endl;
            } else {
                std::cerr << "Ошибка: не удалось создать файл PK: " 
                          << table.pk_sequence_file << std::endl;
            }
        }
        
        table.data_files.clear();
        
        try {
            for (const auto& entry : fs::directory_iterator(table.directory_path)) {
                if (entry.path().extension() == ".csv") {
                    table.data_files.push_back(entry.path().string());
                }
            }
        } catch (const fs::filesystem_error& e) {
            std::cerr << "Ошибка при чтении директории: " << e.what() << std::endl;
        }
        
        std::sort(table.data_files.begin(), table.data_files.end(),
                  [](const std::string& a, const std::string& b) {
                      try {
                          int num_a = std::stoi(fs::path(a).stem().string());
                          int num_b = std::stoi(fs::path(b).stem().string());
                          return num_a < num_b;
                      } catch (...) {
                          return a < b;
                      }
                  });
        
        if (table.data_files.empty()) {
            std::string first_data_file = table.directory_path + "/1.csv";
            std::ofstream output_file(first_data_file);
            
            if (!output_file.is_open()) {
                std::cerr << "Ошибка: не удалось создать файл данных: " 
                          << first_data_file << std::endl;
                continue;
            }
            
            for (size_t j = 0; j < table.columns.size(); ++j) {
                output_file << table.columns[j];
                if (j + 1 < table.columns.size()) {
                    output_file << ",";
                }
            }
            output_file << "\n";
            output_file.close();
            
            table.data_files.push_back(first_data_file);
            std::cout << "Создан файл данных: " << first_data_file << std::endl;
        } else {
            std::cout << "Найдено файлов данных: " << table.data_files.size() 
                      << " для таблицы " << table.name << std::endl;
        }
        
        table.lock_file_path = table.directory_path + "/" + table.name + "_lock";
        
        if (fs::exists(table.lock_file_path)) {
            try {
                fs::remove(table.lock_file_path);
                std::cout << "Удалена старая блокировка: " << table.lock_file_path << std::endl;
            } catch (const fs::filesystem_error& e) {
                std::cerr << "Ошибка при удалении блокировки: " << e.what() << std::endl;
            }
        }
    }
    
    std::cout << "Инициализация таблиц завершена успешно!" << std::endl;
}