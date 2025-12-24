#include "../include/StringVector.h"

StringVector::StringVector() : data(nullptr), capacity(0), count(0) {}

StringVector::StringVector(size_t initial_capacity) : capacity(initial_capacity), count(0) {
    data = new std::string[capacity];
}

StringVector::~StringVector() {
    delete[] data;
}

StringVector::StringVector(const StringVector& other) : capacity(other.capacity), count(other.count) {
    data = new std::string[capacity];
    for (size_t i = 0; i < count; ++i) {
        data[i] = other.data[i];
    }
}

StringVector::StringVector(StringVector&& other) noexcept 
    : data(other.data), capacity(other.capacity), count(other.count) {
    other.data = nullptr;
    other.capacity = 0;
    other.count = 0;
}

StringVector& StringVector::operator=(const StringVector& other) {
    if (this != &other) {
        delete[] data;
        capacity = other.capacity;
        count = other.count;
        data = new std::string[capacity];
        for (size_t i = 0; i < count; ++i) {
            data[i] = other.data[i];
        }
    }
    return *this;
}

StringVector& StringVector::operator=(StringVector&& other) noexcept {
    if (this != &other) {
        delete[] data;
        data = other.data;
        capacity = other.capacity;
        count = other.count;
        other.data = nullptr;
        other.capacity = 0;
        other.count = 0;
    }
    return *this;
}

void StringVector::push_back(const std::string& value) {
    if (count >= capacity) {
        size_t new_capacity = capacity == 0 ? 4 : capacity * 2;
        std::string* new_data = new std::string[new_capacity];
        for (size_t i = 0; i < count; ++i) {
            new_data[i] = data[i];
        }
        delete[] data;
        data = new_data;
        capacity = new_capacity;
    }
    data[count++] = value;
}

std::string& StringVector::operator[](size_t index) { 
    return data[index]; 
}

const std::string& StringVector::operator[](size_t index) const { 
    return data[index]; 
}

size_t StringVector::size() const { 
    return count; 
}

bool StringVector::empty() const { 
    return count == 0; 
}

void StringVector::clear() {
    delete[] data;
    data = nullptr;
    capacity = 0;
    count = 0;
}

void StringVector::reserve(size_t new_capacity) {
    if (new_capacity > capacity) {
        std::string* new_data = new std::string[new_capacity];
        for (size_t i = 0; i < count; ++i) {
            new_data[i] = data[i];
        }
        delete[] data;
        data = new_data;
        capacity = new_capacity;
    }
}

std::string* StringVector::begin() { 
    return data; 
}

const std::string* StringVector::begin() const { 
    return data; 
}

std::string* StringVector::end() { 
    return data + count; 
}

const std::string* StringVector::end() const { 
    return data + count; 
}

void StringVector::erase(size_t index) {
    if (index >= count) return;
    for (size_t i = index; i < count - 1; ++i) {
        data[i] = data[i + 1];
    }
    count--;
}

void StringVector::insert(size_t index, const std::string& value) {
    if (index > count) return;
    
    if (count >= capacity) {
        size_t new_capacity = capacity == 0 ? 4 : capacity * 2;
        std::string* new_data = new std::string[new_capacity];
        for (size_t i = 0; i < index; ++i) {
            new_data[i] = data[i];
        }
        new_data[index] = value;
        for (size_t i = index; i < count; ++i) {
            new_data[i + 1] = data[i];
        }
        delete[] data;
        data = new_data;
        capacity = new_capacity;
    } else {
        for (size_t i = count; i > index; --i) {
            data[i] = data[i - 1];
        }
        data[index] = value;
    }
    count++;
}