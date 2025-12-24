#include "../include/Database.h"
#include "../include/Query.h"
#include <locale.h>
#include <iostream>

int main() {
    setlocale(LC_ALL, "ru_RU.UTF-8");
    
    try {
        DatabaseSchema database = DatabaseSchema::loadFromFile("schema.json");
        
        database.initializeTables();
        
        std::cout << "База данных '" << database.name << "' инициализирована успешно.\n";
        std::cout << "Введите SQL-команды, завершая каждую точкой с запятой (;)\n";
        std::cout << "Для выхода нажмите Ctrl+D (Linux/Mac) или Ctrl+Z (Windows)\n\n";
        
        while (true) {
            std::cout << database.name << "> ";
            std::string command = readCompleteCommand(std::cin);
            
            if (command.empty()) {
                std::cout << "\nЗавершение работы.\n";
                break;
            }
            
            executeCommand(command, database);
        }
        
    } catch (const std::exception& error) {
        std::cerr << "Критическая ошибка: " << error.what() << "\n";
        return 1;
    }
    
    return 0;
}