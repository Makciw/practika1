#ifndef STRING_VECTOR_H
#define STRING_VECTOR_H

#include <string>

class StringVector {
private:
    std::string* data;
    size_t capacity;
    size_t count;

public:
    StringVector();
    StringVector(size_t initial_capacity);
    ~StringVector();
    
    StringVector(const StringVector& other);
    StringVector(StringVector&& other) noexcept;
    
    StringVector& operator=(const StringVector& other);
    StringVector& operator=(StringVector&& other) noexcept;
    
    void push_back(const std::string& value);
    std::string& operator[](size_t index);
    const std::string& operator[](size_t index) const;
    size_t size() const;
    bool empty() const;
    void clear();
    void reserve(size_t new_capacity);
    
    std::string* begin();
    const std::string* begin() const;
    std::string* end();
    const std::string* end() const;

    void erase(size_t index);
    void insert(size_t index, const std::string& value);
};

using Vector = StringVector;

#endif