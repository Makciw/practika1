#ifndef HASH_MAP_H
#define HASH_MAP_H

#include "StringVector.h"
#include <string>

template<typename ValueType>
class HashMap {
private:
    struct HashMapNode {
        std::string key;
        ValueType value;
        HashMapNode* next;
        
        HashMapNode(const std::string& k, const ValueType& v) : key(k), value(v), next(nullptr) {}
    };
    
    HashMapNode** table;
    size_t table_size;
    size_t item_count;
    
    size_t hash_function(const std::string& key) const {
        size_t hash = 0;
        for (char c : key) {
            hash = (hash * 31 + c) % table_size;
        }
        return hash;
    }
    
    void rehash() {
        size_t new_size = table_size * 2;
        HashMapNode** new_table = new HashMapNode*[new_size];
        for (size_t i = 0; i < new_size; ++i) {
            new_table[i] = nullptr;
        }
        
        for (size_t i = 0; i < table_size; ++i) {
            HashMapNode* node = table[i];
            while (node) {
                HashMapNode* next = node->next;
                size_t new_index = 0;
                for (char c : node->key) {
                    new_index = (new_index * 31 + c) % new_size;
                }
                node->next = new_table[new_index];
                new_table[new_index] = node;
                node = next;
            }
        }
        
        delete[] table;
        table = new_table;
        table_size = new_size;
    }
    
public:
    HashMap(size_t initial_capacity = 100) : table_size(initial_capacity), item_count(0) {
        table = new HashMapNode*[table_size];
        for (size_t i = 0; i < table_size; ++i) {
            table[i] = nullptr;
        }
    }
    
    ~HashMap() {
        clear();
        delete[] table;
    }
    
    void insert(const std::string& key, const ValueType& value) {
        if (table_size == 0 || static_cast<double>(item_count) / table_size > 0.7) {
            rehash();
        }
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        
        while (node) {
            if (node->key == key) {
                node->value = value;
                return;
            }
            node = node->next;
        }
        
        HashMapNode* new_node = new HashMapNode(key, value);
        new_node->next = table[index];
        table[index] = new_node;
        item_count++;
    }
    
    bool contains(const std::string& key) const {
        if (table_size == 0) return false;
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        
        while (node) {
            if (node->key == key) {
                return true;
            }
            node = node->next;
        }
        
        return false;
    }
    
    ValueType& operator[](const std::string& key) {
        if (table_size == 0 || static_cast<double>(item_count) / table_size > 0.7) {
            rehash();
        }
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        
        while (node) {
            if (node->key == key) {
                return node->value;
            }
            node = node->next;
        }
        
        HashMapNode* new_node = new HashMapNode(key, ValueType());
        new_node->next = table[index];
        table[index] = new_node;
        item_count++;
        return new_node->value;
    }
    
    ValueType* find(const std::string& key) {
        if (table_size == 0) return nullptr;
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        
        while (node) {
            if (node->key == key) {
                return &node->value;
            }
            node = node->next;
        }
        
        return nullptr;
    }
    
    const ValueType* find(const std::string& key) const {
        if (table_size == 0) return nullptr;
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        
        while (node) {
            if (node->key == key) {
                return &node->value;
            }
            node = node->next;
        }
        
        return nullptr;
    }
    
    bool erase(const std::string& key) {
        if (table_size == 0) return false;
        
        size_t index = hash_function(key);
        HashMapNode* node = table[index];
        HashMapNode* prev = nullptr;
        
        while (node) {
            if (node->key == key) {
                if (prev) {
                    prev->next = node->next;
                } else {
                    table[index] = node->next;
                }
                delete node;
                item_count--;
                return true;
            }
            prev = node;
            node = node->next;
        }
        
        return false;
    }
    
    size_t size() const { 
        return item_count; 
    }
    
    bool empty() const { 
        return item_count == 0; 
    }
    
    void clear() {
        for (size_t i = 0; i < table_size; ++i) {
            HashMapNode* node = table[i];
            while (node) {
                HashMapNode* next = node->next;
                delete node;
                node = next;
            }
            table[i] = nullptr;
        }
        item_count = 0;
    }
    
    StringVector keys() const {
        StringVector result;
        for (size_t i = 0; i < table_size; ++i) {
            HashMapNode* node = table[i];
            while (node) {
                result.push_back(node->key);
                node = node->next;
            }
        }
        return result;
    }
};

#endif