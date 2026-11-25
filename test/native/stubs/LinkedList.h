#pragma once

#include <vector>
#include <cstddef>

template <typename T>
class LinkedList {
public:
    LinkedList() = default;

    int size() const { return static_cast<int>(items_.size()); }

    void add(const T& value) { items_.push_back(value); }

    T& get(int index) { return items_.at(static_cast<size_t>(index)); }
    const T& get(int index) const { return items_.at(static_cast<size_t>(index)); }

    typename std::vector<T>::iterator begin() { return items_.begin(); }
    typename std::vector<T>::iterator end() { return items_.end(); }

private:
    std::vector<T> items_;
};
