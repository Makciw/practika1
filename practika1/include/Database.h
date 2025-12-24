#ifndef DATABASE_H
#define DATABASE_H

#include "HashMap.h"
#include "StringVector.h"
#include <string>
#include <fstream>
#include <filesystem>
#include <functional>

enum class QueryType {
    INSERT,
    DELETE,
    SELECT,
    UNKNOWN
};

enum class ExpressionType {
    PREDICATE,
    AND,
    OR
};

struct QueryPredicate {
    std::string left_table;
    std::string left_column;
    std::string right_table;
    std::string right_column;
    std::string literal_value;
};

struct ExpressionNode {
    ExpressionType type;
    QueryPredicate predicate;
    ExpressionNode* left;
    ExpressionNode* right;
    
    ExpressionNode(ExpressionType t = ExpressionType::PREDICATE);
    ~ExpressionNode();
};

struct DatabaseTable {
    std::string name;
    Vector columns;
    int max_rows_per_file = 1000;
    std::string directory_path;
    Vector data_files;
    std::string lock_file_path;
    std::string pk_sequence_file;
    int current_pk;
    
    bool isLocked() const;
    bool lock();
    void unlock();
    int getColumnIndex(const std::string& column_name) const;
    std::string getOrCreateDataFile();
    int getNextPrimaryKey();
};

struct DatabaseSchema {
    std::string name;
    int max_rows_per_file = 1000;
    HashMap<DatabaseTable> tables;
    
    static DatabaseSchema loadFromFile(const std::string& filename);
    void initializeTables();
};

Vector parseCSVLine(const std::string& line);
std::string escapeCSVField(const std::string& field);
void appendRowToCSV(const std::string& filename, const Vector& row);

class CSVReader {
private:
    std::ifstream file_stream;
    std::string header_line;
    bool is_valid;
    
public:
    CSVReader(const std::string& filename);
    bool readNextRow(Vector& output_row);
    bool isValid() const;
};

#endif