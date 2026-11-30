#ifndef DYNAMIC_ARRAY_H
#define DYNAMIC_ARRAY_H

#include <algorithm>
#include <cstddef>
#include <limits>
#include <stdexcept>

template <typename T>
class DynamicArray
{
private:
    T* data;
    std::size_t size;
    std::size_t capacity;

    static constexpr std::size_t max_size =
        static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(T);

    bool CheckIndex(std::size_t index) const
    {
        if (index >= size)
        {
            throw std::out_of_range("Index out of range");
        }

        return true;
    }

public:
    DynamicArray() : data(nullptr), size(0), capacity(0) {}

    DynamicArray(std::size_t size, const T& default_item) : data(nullptr), size(size), capacity(size)
    {
        if (size > max_size)
        {
            throw std::length_error("Array is too large");
        }

        if (size > 0)
        {
            data = new T[size];
            for (std::size_t index = 0; index < size; index++)
            {
                data[index] = default_item;
            }
        }
    }

    DynamicArray(const T* items, std::size_t size) : data(nullptr), size(size), capacity(size)
    {
        if (size > max_size)
        {
            throw std::length_error("Array is too large");
        }

        if (items == nullptr && size > 0)
        {
            throw std::invalid_argument("Source array is null");
        }

        if (size > 0)
        {
            data = new T[size];
            for (std::size_t index = 0; index < size; index++)
            {
                data[index] = items[index];
            }
        }
    }

    DynamicArray(const DynamicArray<T>& other) : data(nullptr), size(other.size), capacity(other.capacity)
    {
        if (capacity > 0)
        {
            data = new T[capacity];
            for (std::size_t index = 0; index < size; index++)
            {
                data[index] = other.data[index];
            }
        }
    }

    ~DynamicArray()
    {
        delete[] data;
    }

    DynamicArray<T>& operator=(DynamicArray<T> other)
    {
        std::swap(data, other.data);
        std::swap(size, other.size);
        std::swap(capacity, other.capacity);
        return *this;
    }

    std::size_t GetSize() const
    {
        return size;
    }

    std::size_t GetCapacity() const
    {
        return capacity;
    }

    const T& Get(std::size_t index) const
    {
        CheckIndex(index);
        return data[index];
    }

    T& Get(std::size_t index)
    {
        CheckIndex(index);
        return data[index];
    }

    DynamicArray<T>& Set(std::size_t index, const T& value)
    {
        CheckIndex(index);
        data[index] = value;
        return *this;
    }

    DynamicArray<T>& Append(const T& value)
    {
        if (size == capacity)
        {
            if (capacity == max_size)
            {
                throw std::length_error("Array is too large");
            }

            std::size_t new_capacity = capacity == 0 ? 1 :
                (capacity > max_size / 2 ? max_size : capacity * 2);
            T* new_data = new T[new_capacity];
            for (std::size_t index = 0; index < size; index++)
            {
                new_data[index] = data[index];
            }
            new_data[size] = value;

            delete[] data;
            data = new_data;
            capacity = new_capacity;
        }
        else
        {
            data[size] = value;
        }

        size++;
        return *this;
    }

    DynamicArray<T>& Resize(std::size_t new_size, const T& default_item)
    {
        if (new_size > max_size)
        {
            throw std::length_error("Array is too large");
        }

        if (new_size == size)
        {
            return *this;
        }

        if (new_size > capacity)
        {
            T* new_data = new T[new_size];
            for (std::size_t index = 0; index < size; index++)
            {
                new_data[index] = data[index];
            }
            for (std::size_t index = size; index < new_size; index++)
            {
                new_data[index] = default_item;
            }

            delete[] data;
            data = new_data;
            capacity = new_size;
        }
        else if (new_size > size)
        {
            for (std::size_t index = size; index < new_size; index++)
            {
                data[index] = default_item;
            }
        }

        size = new_size;
        return *this;
    }

    T& operator[](std::size_t index)
    {
        return Get(index);
    }

    const T& operator[](std::size_t index) const
    {
        return Get(index);
    }
};

#endif // DYNAMIC_ARRAY_H
