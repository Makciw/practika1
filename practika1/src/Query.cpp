#include "../include/Query.h"
#include "../include/TableLocker.h"
#include <sstream>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <stdexcept>

void validateWhereConditions(ExpressionNode* node, const DatabaseSchema& schema);

Vector tokenizeWhereClause(const std::string& clause) {
    Vector tokens;
    std::string current_token;
    bool inside_quotes = false;
    char quote_character = 0;
    bool escaped_quote = false;
    
    for (size_t i = 0; i < clause.size(); ++i) {
        char current_char = clause[i];
        
        if (escaped_quote) {
            current_token.push_back(current_char);
            escaped_quote = false;
            continue;
        }
        
        if (inside_quotes) {
            if (current_char == quote_character) {
                if (i + 1 < clause.size() && clause[i + 1] == quote_character) {
                    current_token.push_back(quote_character);
                    i++;
                    escaped_quote = true;
                } else {
                    inside_quotes = false;
                    current_token.push_back(current_char);
                    tokens.push_back(current_token);
                    current_token.clear();
                }
            } else {
                current_token.push_back(current_char);
            }
        } else {
            if (current_char == '\'' || current_char == '"') {
                if (!current_token.empty()) {
                    tokens.push_back(current_token);
                    current_token.clear();
                }
                inside_quotes = true;
                quote_character = current_char;
                current_token.push_back(current_char);
            } else if (isspace(static_cast<unsigned char>(current_char))) {
                if (!current_token.empty()) {
                    tokens.push_back(current_token);
                    current_token.clear();
                }
            } else if (current_char == '=') {
                if (!current_token.empty()) {
                    tokens.push_back(current_token);
                    current_token.clear();
                }
                tokens.push_back("=");
            } else {
                current_token.push_back(current_char);
            }
        }
    }
    
    if (!current_token.empty()) {
        tokens.push_back(current_token);
    }
    
    for (size_t i = 0; i < tokens.size(); ++i) {
        std::string uppercase_token = tokens[i];
        for (auto& ch : uppercase_token) ch = toupper(ch);
        if (uppercase_token == "AND" || uppercase_token == "OR") {
            tokens[i] = uppercase_token;
        }
    }
    
    return tokens;
}

bool parsePredicate(const Vector& tokens, size_t& position, QueryPredicate& predicate) {
    if (position >= tokens.size()) return false;
    
    std::string left_side = tokens[position++];
    size_t dot_position = left_side.find('.');
    if (dot_position == std::string::npos) return false;
    
    predicate.left_table = left_side.substr(0, dot_position);
    predicate.left_column = left_side.substr(dot_position + 1);
    
    if (position >= tokens.size() || tokens[position] != "=") return false;
    position++;
    
    if (position >= tokens.size()) return false;
    std::string right_side = tokens[position++];
    
    if (!right_side.empty() && (right_side.front() == '\'' || right_side.front() == '"')) {
        if (right_side.size() >= 2 && right_side.back() == right_side.front()) {
            std::string value = right_side.substr(1, right_side.size() - 2);
            std::string result;
            for (size_t i = 0; i < value.size(); ++i) {
                if (value[i] == right_side.front() && i + 1 < value.size() && value[i + 1] == right_side.front()) {
                    result.push_back(right_side.front());
                    i++;
                } else {
                    result.push_back(value[i]);
                }
            }
            predicate.literal_value = result;
        } else {
            std::string literal = right_side;
            while (position < tokens.size() && tokens[position].back() != right_side.front()) {
                literal += " " + tokens[position++];
            }
            if (position < tokens.size()) {
                literal += " " + tokens[position++];
            }
            if (literal.size() >= 2) {
                std::string value = literal.substr(1, literal.size() - 2);
                std::string result;
                for (size_t i = 0; i < value.size(); ++i) {
                    if (value[i] == right_side.front() && i + 1 < value.size() && value[i + 1] == right_side.front()) {
                        result.push_back(right_side.front());
                        i++;
                    } else {
                        result.push_back(value[i]);
                    }
                }
                predicate.literal_value = result;
            }
        }
        return true;
    } else {
        size_t dot_position2 = right_side.find('.');
        if (dot_position2 == std::string::npos) return false;
        
        predicate.right_table = right_side.substr(0, dot_position2);
        predicate.right_column = right_side.substr(dot_position2 + 1);
        return true;
    }
}

ExpressionNode* parseWhereExpression(const std::string& where_clause) {
    auto tokens = tokenizeWhereClause(where_clause);
    if (tokens.empty()) return nullptr;
    
    struct ExpressionElement {
        ExpressionNode* node;
        std::string operator_name;
    };
    
    ExpressionElement* elements = new ExpressionElement[tokens.size()];
    size_t elements_count = 0;
    size_t position = 0;
    
    while (position < tokens.size()) {
        QueryPredicate predicate;
        if (!parsePredicate(tokens, position, predicate)) {
            delete[] elements;
            return nullptr;
        }
        
        ExpressionNode* node = new ExpressionNode(ExpressionType::PREDICATE);
        node->predicate = predicate;
        elements[elements_count] = {node, ""};
        elements_count++;
        
        if (position < tokens.size()) {
            std::string op = tokens[position++];
            if (op != "AND" && op != "OR") {
                delete[] elements;
                return nullptr;
            }
            elements[elements_count - 1].operator_name = op;
        }
    }
    
    if (elements_count == 0) {
        delete[] elements;
        return nullptr;
    }
    
    ExpressionElement* processed_elements = new ExpressionElement[elements_count];
    size_t processed_count = 0;
    processed_elements[0] = elements[0];
    processed_count++;
    
    for (size_t i = 1; i < elements_count; ++i) {
        std::string previous_operator = elements[i - 1].operator_name;
        
        if (previous_operator == "AND") {
            ExpressionNode* parent = new ExpressionNode(ExpressionType::AND);
            parent->left = processed_elements[processed_count - 1].node;
            parent->right = elements[i].node;
            processed_elements[processed_count - 1].node = parent;
            processed_elements[processed_count - 1].operator_name = elements[i].operator_name;
        } else {
            processed_elements[processed_count] = elements[i];
            processed_count++;
        }
    }
    
    ExpressionNode* root = processed_elements[0].node;
    for (size_t i = 1; i < processed_count; ++i) {
        ExpressionNode* parent = new ExpressionNode(ExpressionType::OR);
        parent->left = root;
        parent->right = processed_elements[i].node;
        root = parent;
    }
    
    delete[] elements;
    delete[] processed_elements;
    
    return root;
}

bool evaluatePredicate(const QueryPredicate& predicate, const HashMap<std::string>& context) {
    std::string left_key = predicate.left_table + "." + predicate.left_column;
    const std::string* left_value_ptr = context.find(left_key);
    
    if (!left_value_ptr) {
        return false;
    }
    
    const std::string& left_value = *left_value_ptr;
    
    if (!predicate.literal_value.empty()) {
        return left_value == predicate.literal_value;
    } else {
        std::string right_key = predicate.right_table + "." + predicate.right_column;
        const std::string* right_value_ptr = context.find(right_key);
        if (!right_value_ptr) return false;
        
        return left_value == *right_value_ptr;
    }
}

bool evaluateExpression(ExpressionNode* node, const HashMap<std::string>& context) {
    if (!node) return true;
    
    switch (node->type) {
        case ExpressionType::PREDICATE:
            return evaluatePredicate(node->predicate, context);
        case ExpressionType::AND:
            return evaluateExpression(node->left, context) && 
                   evaluateExpression(node->right, context);
        case ExpressionType::OR:
            return evaluateExpression(node->left, context) || 
                   evaluateExpression(node->right, context);
        default:
            return false;
    }
}

void executeInsertCommand(const std::string& command, DatabaseSchema& schema) {
    std::regex insert_pattern(
        R"(^\s*INSERT\s+INTO\s+([A-Za-z0-9_]+)\s+VALUES\s*\((.*)\)\s*$)", 
        std::regex_constants::icase
    );
    
    std::smatch match;
    if (!std::regex_search(command, match, insert_pattern)) {
        std::cerr << "Ошибка INSERT: неверный синтаксис команды\n";
        return;
    }
    
    std::string table_name = match[1];
    std::string values_string = match[2];
    
    DatabaseTable* table_ptr = schema.tables.find(table_name);
    if (!table_ptr) {
        std::cerr << "Ошибка INSERT: таблица '" << table_name << "' не найдена\n";
        return;
    }
    
    DatabaseTable& table = *table_ptr;
    
    Vector values = parseCSVLine(values_string);
    
    int next_pk = table.getNextPrimaryKey();
    
    Vector values_with_pk;
    values_with_pk.push_back(std::to_string(next_pk));
    
    for (size_t i = 0; i < values.size(); ++i) {
        values_with_pk.push_back(values[i]);
    }
    
    if (values_with_pk.size() != table.columns.size()) {
        std::cerr << "Ошибка INSERT: неверное количество значений. Ожидается " 
                  << table.columns.size() << " (включая PK), получено " 
                  << values_with_pk.size() << "\n";
        std::cerr << "Колонки таблицы " << table.name << ": ";
        for (size_t i = 0; i < table.columns.size(); ++i) {
            std::cerr << table.columns[i];
            if (i + 1 < table.columns.size()) {
                std::cerr << ", ";
            }
        }
        std::cerr << "\n";
        return;
    }
    
    TableLocker locker(table.lock_file_path);
    
    if (!locker.acquireLock()) {
        std::cerr << "Ошибка INSERT: не удалось заблокировать таблицу '" 
                  << table_name << "' (таймаут)\n";
        return;
    }
    
    std::string target_file = table.getOrCreateDataFile();
    if (target_file.empty()) {
        std::cerr << "Ошибка INSERT: не удалось получить файл для записи\n";
        return;
    }
    
    appendRowToCSV(target_file, values_with_pk);
    
    std::cout << "INSERT выполнен успешно. Добавлена строка с PK=" 
              << next_pk << " в таблицу '" << table_name << "'\n";
}

void executeDeleteCommand(const std::string& command, DatabaseSchema& schema) {
    std::regex delete_pattern(
        R"(^\s*DELETE\s+FROM\s+([A-Za-z0-9_]+)\s*(?:WHERE\s+(.*))?\s*$)", 
        std::regex_constants::icase
    );
    
    std::smatch match;
    if (!std::regex_search(command, match, delete_pattern)) {
        std::cerr << "Ошибка DELETE: неверный синтаксис команды\n";
        return;
    }
    
    std::string table_name = match[1];
    std::string where_clause = (match.size() >= 3) ? match[2].str() : "";
    
    DatabaseTable* table_ptr = schema.tables.find(table_name);
    if (!table_ptr) {
        std::cerr << "Ошибка DELETE: таблица '" << table_name << "' не найдена\n";
        return;
    }
    
    DatabaseTable& table = *table_ptr;
    ExpressionNode* where_expression = nullptr;
    
    if (!where_clause.empty()) {
        where_expression = parseWhereExpression(where_clause);
        if (!where_expression) {
            std::cerr << "Ошибка DELETE: не удалось разобрать условие WHERE\n";
            return;
        }
        
        try {
            validateWhereConditions(where_expression, schema);
        } catch (const std::exception& e) {
            std::cerr << "Ошибка DELETE в условии WHERE: " << e.what() << "\n";
            delete where_expression;
            return;
        }
    }
    
    TableLocker locker(table.lock_file_path);
    if (!locker.acquireLock()) {
        std::cerr << "Ошибка DELETE: не удалось заблокировать таблицу '" 
                  << table_name << "' (таймаут)\n";
        if (where_expression) delete where_expression;
        return;
    }
    
    int deleted_count = 0;
    
    bool delete_all = (where_expression == nullptr);
    
    if (delete_all) {
        std::cout << "ВНИМАНИЕ: Выполняется DELETE без WHERE - будут удалены ВСЕ строки из таблицы '" 
                  << table_name << "'\n";
        std::cout << "Вы уверены? (y/n): ";
        std::string response;
        std::getline(std::cin, response);
        
        if (response != "y" && response != "Y") {
            std::cout << "Операция отменена\n";
            if (where_expression) delete where_expression;
            return;
        }
    }
    
    for (size_t file_idx = 0; file_idx < table.data_files.size(); ++file_idx) {
        const std::string& data_file = table.data_files[file_idx];
        fs::path temp_file = fs::path(data_file).parent_path() / 
                            (fs::path(data_file).stem().string() + "_temp.csv");
        
        std::ifstream input_file(data_file);
        std::ofstream output_file(temp_file.string());
        
        if (!input_file.is_open() || !output_file.is_open()) {
            std::cerr << "Ошибка DELETE: не удалось открыть файл " << data_file << "\n";
            continue;
        }
        
        std::string header;
        if (!getline(input_file, header)) {
            std::cerr << "Ошибка DELETE: файл " << data_file << " пуст или поврежден\n";
            input_file.close();
            output_file.close();
            continue;
        }
        output_file << header << "\n";
        
        Vector row_values;
        std::string line;
        int file_deleted_count = 0;
        
        while (getline(input_file, line)) {
            if (line.empty() || line.find_first_not_of(" \t\r\n") == std::string::npos) {
                output_file << "\n";
                continue;
            }
            
            row_values = parseCSVLine(line);
            
            if (delete_all) {
                deleted_count++;
                file_deleted_count++;
                continue;
            }
            
            HashMap<std::string> context;
            
            for (size_t i = 0; i < row_values.size() && i < table.columns.size(); ++i) {
                context[table.name + "." + table.columns[i]] = row_values[i];
            }
            
            bool matches_condition = evaluateExpression(where_expression, context);
            
            if (!matches_condition) {
                for (size_t i = 0; i < row_values.size(); ++i) {
                    output_file << escapeCSVField(row_values[i]);
                    
                    if (i + 1 < row_values.size()) {
                        output_file << ",";
                    }
                }
                output_file << "\n";
            } else {
                deleted_count++;
                file_deleted_count++;
                
                if (row_values.size() > 0) {
                    std::cout << "Удалена строка с PK=" << row_values[0] 
                              << " из таблицы '" << table_name << "'\n";
                }
            }
        }
        
        input_file.close();
        output_file.close();
        
        if (file_deleted_count > 0) {
            try {
                fs::rename(temp_file, data_file);
                std::cout << "Файл " << data_file << " обновлен, удалено строк: " 
                          << file_deleted_count << "\n";
            } catch (const fs::filesystem_error& e) {
                std::cerr << "Ошибка при обновлении файла " << data_file 
                          << ": " << e.what() << "\n";
            }
        } else {
            try {
                fs::remove(temp_file);
            } catch (...) {
            }
        }
    }
    
    if (where_expression) {
        delete where_expression;
    }
    
    std::cout << "DELETE выполнен успешно, удалено строк: " << deleted_count 
              << " из таблицы '" << table_name << "'\n";
    
    if (delete_all && deleted_count > 0) {
        table.current_pk = 0;
        std::ofstream pk_file(table.pk_sequence_file);
        if (pk_file.is_open()) {
            pk_file << table.current_pk;
            pk_file.close();
            std::cout << "PK последовательность сброшена в таблице '" << table_name << "'\n";
        }
    }
}

void executeSelectCommand(const std::string& command, DatabaseSchema& schema) {
    std::regex select_pattern(
        R"(^\s*SELECT\s+(.*?)\s+FROM\s+([A-Za-z0-9_,\s]+)(?:\s+WHERE\s+(.*))?\s*$)", 
        std::regex_constants::icase
    );
    
    std::smatch match;
    if (!std::regex_search(command, match, select_pattern)) {
        std::cerr << "Ошибка SELECT: неверный синтаксис команды\n";
        return;
    }
    
    std::string columns_string = match[1].str();
    std::string tables_string = match[2].str();
    std::string where_clause = (match.size() >= 4) ? match[3].str() : "";
    
    auto trim = [](const std::string& str) {
        size_t first = str.find_first_not_of(' ');
        if (first == std::string::npos) return std::string();
        size_t last = str.find_last_not_of(' ');
        return str.substr(first, last - first + 1);
    };
    
    columns_string = trim(columns_string);
    tables_string = trim(tables_string);
    
    Vector selected_columns;
    if (columns_string == "*") {
        selected_columns.push_back("*");
    } else {
        std::stringstream columns_stream(columns_string);
        std::string column;
        while (getline(columns_stream, column, ',')) {
            selected_columns.push_back(trim(column));
        }
    }
    
    Vector table_names;
    std::stringstream tables_stream(tables_string);
    std::string table_name;
    while (getline(tables_stream, table_name, ',')) {
        table_names.push_back(trim(table_name));
    }
    
    if (table_names.empty()) {
        std::cerr << "Ошибка SELECT: не указаны таблицы в FROM\n";
        return;
    }
    
    std::vector<DatabaseTable*> tables_to_process;
    for (size_t i = 0; i < table_names.size(); ++i) {
        DatabaseTable* table_ptr = schema.tables.find(table_names[i]);
        if (!table_ptr) {
            std::cerr << "Ошибка SELECT: таблица '" << table_names[i] << "' не найдена\n";
            return;
        }
        tables_to_process.push_back(table_ptr);
    }
    
    ExpressionNode* where_expression = nullptr;
    if (!where_clause.empty()) {
        where_expression = parseWhereExpression(where_clause);
        if (!where_expression) {
            std::cerr << "Ошибка SELECT: не удалось разобрать условие WHERE\n";
            return;
        }
    }
    
    Vector output_columns;
    if (selected_columns.size() == 1 && selected_columns[0] == "*") {
        for (size_t i = 0; i < tables_to_process.size(); ++i) {
            DatabaseTable* table_ptr = tables_to_process[i];
            for (size_t j = 0; j < table_ptr->columns.size(); ++j) {
                output_columns.push_back(table_ptr->name + "." + table_ptr->columns[j]);
            }
        }
    } else {
        for (size_t i = 0; i < selected_columns.size(); ++i) {
            std::string column_name = selected_columns[i];
            
            if (column_name.find('.') == std::string::npos) {
                bool found = false;
                for (size_t j = 0; j < tables_to_process.size() && !found; ++j) {
                    DatabaseTable* table_ptr = tables_to_process[j];
                    for (size_t k = 0; k < table_ptr->columns.size(); ++k) {
                        if (table_ptr->columns[k] == column_name) {
                            output_columns.push_back(table_ptr->name + "." + column_name);
                            found = true;
                            break;
                        }
                    }
                }
                if (!found) {
                    std::cerr << "Ошибка SELECT: колонка '" << column_name 
                              << "' не найдена в указанных таблицах\n";
                    if (where_expression) delete where_expression;
                    return;
                }
            } else {
                output_columns.push_back(column_name);
            }
        }
    }
    
    for (size_t i = 0; i < output_columns.size(); ++i) {
        size_t dot_pos = output_columns[i].find('.');
        if (dot_pos == std::string::npos) {
            std::cerr << "Ошибка SELECT: неверный формат колонки '" 
                      << output_columns[i] << "'\n";
            if (where_expression) delete where_expression;
            return;
        }
        
        std::string table_name = output_columns[i].substr(0, dot_pos);
        std::string column_name = output_columns[i].substr(dot_pos + 1);
        
        DatabaseTable* table_ptr = schema.tables.find(table_name);
        if (!table_ptr) {
            std::cerr << "Ошибка SELECT: таблица '" << table_name 
                      << "' не найдена для колонки '" << output_columns[i] << "'\n";
            if (where_expression) delete where_expression;
            return;
        }
        
        bool column_found = false;
        for (size_t j = 0; j < table_ptr->columns.size(); ++j) {
            if (table_ptr->columns[j] == column_name) {
                column_found = true;
                break;
            }
        }
        
        if (!column_found) {
            std::cerr << "Ошибка SELECT: колонка '" << column_name 
                      << "' не найдена в таблице '" << table_name << "'\n";
            std::cerr << "Доступные колонки в таблице '" << table_name << "': ";
            for (size_t j = 0; j < table_ptr->columns.size(); ++j) {
                std::cerr << table_ptr->columns[j];
                if (j + 1 < table_ptr->columns.size()) {
                    std::cerr << ", ";
                }
            }
            std::cerr << "\n";
            if (where_expression) delete where_expression;
            return;
        }
    }
    
    std::cout << "\nРезультат SELECT:\n";
    for (size_t i = 0; i < output_columns.size(); ++i) {
        if (i > 0) std::cout << " | ";
        std::cout << output_columns[i];
    }
    std::cout << "\n" << std::string(output_columns.size() * 15, '-') << "\n";
    
    std::vector<TableLocker*> table_locks;
    
    for (size_t i = 0; i < tables_to_process.size(); ++i) {
        DatabaseTable* table = tables_to_process[i];
        TableLocker* locker = new TableLocker(table->lock_file_path);
        
        if (!locker->acquireLock(100)) {
            std::cerr << "Предупреждение: таблица '" << table->name 
                      << "' заблокирована, операция SELECT может быть неполной\n";
            delete locker;
            table_locks.push_back(nullptr);
        } else {
            table_locks.push_back(locker);
        }
    }
    
    HashMap<std::string> context;
    int row_count = 0;
    
    struct TableState {
        DatabaseTable* table;
        size_t current_file_idx;
        std::unique_ptr<CSVReader> reader;
        Vector current_row;
        bool has_more_rows;
    };
    
    std::vector<TableState> table_states;
    
    for (size_t i = 0; i < tables_to_process.size(); ++i) {
        TableState state;
        state.table = tables_to_process[i];
        state.current_file_idx = 0;
        state.has_more_rows = false;
        
        if (!state.table->data_files.empty()) {
            state.reader = std::make_unique<CSVReader>(state.table->data_files[0]);
            if (state.reader->isValid()) {
                state.has_more_rows = state.reader->readNextRow(state.current_row);
            }
        }
        
        table_states.push_back(std::move(state));
    }
    
    auto advanceTable = [](TableState& state) -> bool {
        if (!state.reader || !state.reader->isValid()) {
            return false;
        }
        
        if (state.reader->readNextRow(state.current_row)) {
            return true;
        }
        
        state.current_file_idx++;
        if (state.current_file_idx >= state.table->data_files.size()) {
            return false;
        }
        
        state.reader = std::make_unique<CSVReader>(state.table->data_files[state.current_file_idx]);
        if (!state.reader->isValid()) {
            return false;
        }
        
        return state.reader->readNextRow(state.current_row);
    };
    
    auto resetTable = [](TableState& state) -> bool {
        state.current_file_idx = 0;
        if (state.table->data_files.empty()) {
            return false;
        }
        
        state.reader = std::make_unique<CSVReader>(state.table->data_files[0]);
        if (!state.reader->isValid()) {
            return false;
        }
        
        return state.reader->readNextRow(state.current_row);
    };
    
    bool has_more_combinations = true;
    
    while (has_more_combinations) {
        context.clear();
        
        bool all_tables_have_data = true;
        for (size_t i = 0; i < table_states.size(); ++i) {
            if (!table_states[i].has_more_rows) {
                all_tables_have_data = false;
                break;
            }
            
            DatabaseTable* table = table_states[i].table;
            const Vector& row = table_states[i].current_row;
            
            for (size_t j = 0; j < row.size() && j < table->columns.size(); ++j) {
                context[table->name + "." + table->columns[j]] = row[j];
            }
        }
        
        if (all_tables_have_data && evaluateExpression(where_expression, context)) {
            for (size_t i = 0; i < output_columns.size(); ++i) {
                if (i > 0) std::cout << " | ";
                
                const std::string* value_ptr = context.find(output_columns[i]);
                if (value_ptr) {
                    std::string value = *value_ptr;
                    if (value.length() > 12) {
                        value = value.substr(0, 9) + "...";
                    }
                    std::cout << std::left << std::setw(12) << value;
                } else {
                    std::cout << std::left << std::setw(12) << "NULL";
                }
            }
            std::cout << "\n";
            row_count++;
        }
        
        int table_idx = static_cast<int>(table_states.size()) - 1;
        
        while (table_idx >= 0) {
            if (advanceTable(table_states[table_idx])) {
                break;
            } else {
                if (resetTable(table_states[table_idx])) {
                    table_idx--;
                } else {
                    has_more_combinations = false;
                    break;
                }
            }
        }
        
        if (table_idx < 0) {
            has_more_combinations = false;
        }
    }
    
    for (size_t i = 0; i < table_locks.size(); ++i) {
        if (table_locks[i]) {
            delete table_locks[i];
        }
    }
    
    if (where_expression) {
        delete where_expression;
    }
    
    std::cout << "\nНайдено строк: " << row_count << "\n";
}

void executeCommand(const std::string& command, DatabaseSchema& schema) {
    if (command.empty()) return;
    
    std::string command_uppercase = command;
    for (auto& ch : command_uppercase) ch = toupper(ch);
    
    if (command_uppercase.rfind("INSERT", 0) == 0) {
        executeInsertCommand(command, schema);
    } else if (command_uppercase.rfind("DELETE", 0) == 0) {
        executeDeleteCommand(command, schema);
    } else if (command_uppercase.rfind("SELECT", 0) == 0) {
        executeSelectCommand(command, schema);
    } else {
        std::cerr << "Ошибка: неизвестная команда\n";
    }
}

std::string readCompleteCommand(std::istream& input) {
    std::string buffer;
    std::string line;
    
    while (true) {
        if (!getline(input, line)) {
            return buffer.empty() ? "" : buffer;
        }
        
        buffer += line + " ";
        size_t semicolon_pos = buffer.find(';');
        
        if (semicolon_pos != std::string::npos) {
            std::string command = buffer.substr(0, semicolon_pos);
            buffer.erase(0, semicolon_pos + 1);
            
            auto trim = [](const std::string& str) {
                size_t first = str.find_first_not_of(' ');
                if (first == std::string::npos) return std::string();
                size_t last = str.find_last_not_of(' ');
                return str.substr(first, last - first + 1);
            };
            
            return trim(command);
        }
    }
}

void validateWhereConditions(ExpressionNode* node, const DatabaseSchema& schema) {
    if (!node) return;
    
    if (node->type == ExpressionType::PREDICATE) {
        const QueryPredicate& predicate = node->predicate;
        
        if (!predicate.left_table.empty() && !predicate.left_column.empty()) {
            const DatabaseTable* table_ptr = schema.tables.find(predicate.left_table);
            if (table_ptr) {
                bool column_found = false;
                for (size_t i = 0; i < table_ptr->columns.size(); ++i) {
                    if (table_ptr->columns[i] == predicate.left_column) {
                        column_found = true;
                        break;
                    }
                }
                
                if (!column_found) {
                    throw std::runtime_error("Колонка '" + predicate.left_column + 
                                            "' не найдена в таблице '" + predicate.left_table + "'");
                }
            } else {
                throw std::runtime_error("Таблица '" + predicate.left_table + "' не найдена");
            }
        }
        
        if (!predicate.right_table.empty() && !predicate.right_column.empty()) {
            const DatabaseTable* table_ptr = schema.tables.find(predicate.right_table);
            if (table_ptr) {
                bool column_found = false;
                for (size_t i = 0; i < table_ptr->columns.size(); ++i) {
                    if (table_ptr->columns[i] == predicate.right_column) {
                        column_found = true;
                        break;
                    }
                }
                
                if (!column_found) {
                    throw std::runtime_error("Колонка '" + predicate.right_column + 
                                            "' не найдена в таблице '" + predicate.right_table + "'");
                }
            } else {
                throw std::runtime_error("Таблица '" + predicate.right_table + "' не найдена");
            }
        }
    } else {
        validateWhereConditions(node->left, schema);
        validateWhereConditions(node->right, schema);
    }
}