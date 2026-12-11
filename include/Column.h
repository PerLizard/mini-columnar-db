
#pragma once

#include <cstddef>
#include <vector>

#include "IColumn.h"

template <typename T>
class Column : public IColumn {
   public:
    void append(const T& value);

    typename std::vector<T>::const_reference get(std::size_t index) const;

    std::size_t size() const noexcept override;

    bool empty() const noexcept override;

    void popBack() noexcept override;

   private:
    std::vector<T> data_;
};

template <typename T>
void Column<T>::append(const T& value) {
    data_.push_back(value);
}
template <typename T>
typename std::vector<T>::const_reference Column<T>::get(std::size_t index) const {
    return data_.at(index);
}
template <typename T>
std::size_t Column<T>::size() const noexcept {
    return data_.size();
}
template <typename T>
bool Column<T>::empty() const noexcept {
    return data_.empty();
}

template <typename T>
void Column<T>::popBack() noexcept {
    if (!data_.empty()) {
        data_.pop_back();
    }
}