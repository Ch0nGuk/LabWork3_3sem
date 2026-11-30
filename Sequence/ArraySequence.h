#ifndef ARRAY_SEQUENCE_H
#define ARRAY_SEQUENCE_H

#include <cstddef>
#include <limits>
#include <stdexcept>

#include "Sequence.h"
#include "DynamicArray.h"
#include "ListSequence.h"
#include "IEnumerator.h"

template <typename T> 
class ArraySequence : public Sequence<T>
{
protected:
    DynamicArray<T> data;

    class ArrayEnumerator : public IEnumerator<T>
    {
    protected:
        const ArraySequence<T>* array;
        std::size_t next_index = 0;
        bool has_current = false;
    
    public:
        ArrayEnumerator(const ArraySequence<T>* array_sequence) : array(array_sequence) {}

        bool MoveNext() override
        {
            has_current = next_index < array->GetLength();
            if (has_current)
            {
                ++next_index;
            }
            return has_current;
        }

        const T& Current() const override
        {
            if (!has_current)
            {
                throw std::out_of_range("Enumerator has no current element");
            }
            return array->Get(next_index - 1);
        }
    };

public:
    ArraySequence() : data() {}
    ArraySequence(const T* items, std::size_t size) : data(items, size) {}
    ArraySequence(const DynamicArray<T>& other) : data(other) {}

    virtual ArraySequence<T>* Instance() override = 0;

    const T& GetFirst() const override
    {
        return data.Get(0);
    }
    const T& GetLast() const override
    {
        const std::size_t size = data.GetSize();
        if (size == 0)
        {
            throw std::out_of_range("Array is empty");
        }
        return data.Get(size - 1);
    }
    const T& Get(std::size_t index) const override
    {
        return data.Get(index);
    }
    std::size_t GetLength() const override
    {
        return data.GetSize();
    }

    Sequence<T>* Append(const T& item) override
    {
        return Instance()->AppendInternal(item);
    }

    Sequence<T>* Prepend(const T& item) override
    {
        return Instance()->PrependInternal(item);
    }

    Sequence<T>* InsertAt(std::size_t index, const T& item) override
    {
        return Instance()->InsertAtInternal(index, item);
    }

    Sequence<T>* GetSubsequence(std::size_t start_index, std::size_t end_index) const override
    {
        if (start_index > end_index || end_index >= this->data.GetSize())
        {
            throw std::out_of_range("Index out of range");
        }

        std::size_t sub_size = end_index - start_index + 1;
        DynamicArray<T> sub_data(sub_size, this->data.Get(start_index));
        for (std::size_t ind = 0; ind < sub_size; ind++)
        {
            sub_data.Set(ind, this->data.Get(ind + start_index));
        }

        return CreateSequence(sub_data);
    }

    Sequence<T>* Concat(const Sequence<T>& other) const override
    {
        std::size_t this_size = this->data.GetSize();
        std::size_t other_size = other.GetLength();
        if (other_size > std::numeric_limits<std::size_t>::max() - this_size)
        {
            throw std::length_error("Sequence is too large");
        }
        std::size_t new_size = this_size + other_size;
        if (new_size == 0)
        {
            return CreateSequence(DynamicArray<T>());
        }

        DynamicArray<T> new_arr(new_size, (this_size > 0) ? this->data.Get(0) : other.Get(0));
        for (std::size_t ind = 0; ind < this_size; ind++)
        {
            new_arr.Set(ind, this->data.Get(ind));
        }
        for (std::size_t ind = 0; ind < other_size; ind++)
        {
            new_arr.Set(ind + this_size, other.Get(ind));
        }

        return CreateSequence(new_arr);
    }

    Sequence<T>* Slice(std::size_t start_index, std::size_t count) const override
    {
        std::size_t this_size = this->GetLength();
        if (start_index > this_size || count > this_size - start_index)
        {
            throw std::out_of_range("Index out of range");
        }

        std::size_t new_size = this_size - count;
        if (new_size == 0)
        {
            return CreateSequence(DynamicArray<T>());
        }

        DynamicArray<T> new_arr(
            new_size,
            (start_index > 0) ? this->Get(0) : this->Get(start_index + count));
        std::size_t new_index = 0;

        for (std::size_t index = 0; index < start_index; index++)
        {
            new_arr.Set(new_index, this->Get(index));
            new_index++;
        }

        for (std::size_t index = start_index + count; index < this_size; index++)
        {
            new_arr.Set(new_index, this->Get(index));
            new_index++;
        }

        return CreateSequence(new_arr);
    }

    Sequence<T>* Slice(std::size_t start_index, std::size_t count, const Sequence<T>& replacement) const override
    {
        std::size_t this_size = this->GetLength();
        if (start_index > this_size || count > this_size - start_index)
        {
            throw std::out_of_range("Index out of range");
        }

        std::size_t replacement_size = replacement.GetLength();
        const std::size_t remaining_size = this_size - count;
        if (replacement_size > std::numeric_limits<std::size_t>::max() - remaining_size)
        {
            throw std::length_error("Sequence is too large");
        }
        std::size_t new_size = remaining_size + replacement_size;
        if (new_size == 0)
        {
            return CreateSequence(DynamicArray<T>());
        }

        DynamicArray<T> new_arr(
            new_size,
            (start_index > 0)
                ? this->Get(0)
                : ((replacement_size > 0) ? replacement.Get(0) : this->Get(start_index + count)));
        std::size_t new_index = 0;

        for (std::size_t index = 0; index < start_index; index++)
        {
            new_arr.Set(new_index, this->Get(index));
            new_index++;
        }

        for (std::size_t index = 0; index < replacement_size; index++)
        {
            new_arr.Set(new_index, replacement.Get(index));
            new_index++;
        }

        for (std::size_t index = start_index + count; index < this_size; index++)
        {
            new_arr.Set(new_index, this->Get(index));
            new_index++;
        }

        return CreateSequence(new_arr);
    }

    Sequence<T>* Where(bool (*predicate)(T)) const override
    {
        std::size_t new_size = 0;
        UniquePtr<IEnumerator<T>> enumerator(this->GetEnumerator());
        const T* first_match = nullptr;

        while (enumerator->MoveNext())
        {
            if (predicate(enumerator->Current()))
            {
                if (first_match == nullptr)
                {
                    first_match = &enumerator->Current();
                }
                new_size++;
            }
        }

        if (new_size == 0)
        {
            return CreateSequence(DynamicArray<T>());
        }

        DynamicArray<T> new_arr(new_size, *first_match);
        enumerator.reset(this->GetEnumerator());
        std::size_t new_index = 0;

        while (enumerator->MoveNext())
        {
            if (predicate(enumerator->Current()))
            {
                new_arr.Set(new_index, enumerator->Current());
                new_index++;
            }
        }

        return CreateSequence(new_arr);
    }

    IEnumerator<T>* GetEnumerator() const override
    {
        return new ArrayEnumerator(this);
    }

protected:
    Sequence<T>* AppendInternal(const T& item) override
    {
        this->data.Append(item);

        return this;
    }

    Sequence<T>* PrependInternal(const T& item) override
    {
        std::size_t old_size = this->data.GetSize();
        DynamicArray<T> tmp_array = this->data;
        this->data.Resize(old_size + 1, item);
        for (std::size_t index = 0; index < old_size; index++)
        {
            this->data.Set(index + 1, tmp_array.Get(index));
        }
        this->data.Set(0, item);

        return this;
    }

    Sequence<T>* InsertAtInternal(std::size_t index, const T& item) override
    {
        if (index > this->data.GetSize())
        {
            throw std::out_of_range("Index out of range");
        }
        if (index == 0)
        {
            return PrependInternal(item);
        }
        if (index == this->data.GetSize())
        {
            return AppendInternal(item);
        }
        std::size_t old_size = this->data.GetSize();
        DynamicArray<T> tmp_array = this->data;
        this->data.Resize(old_size + 1, item);
        for (std::size_t ind = index; ind < old_size; ind++)
        {
            this->data.Set(ind + 1, tmp_array.Get(ind));
        }
        this->data.Set(index, item);

        return this;
    }

    virtual ArraySequence<T>* CreateSequence(const DynamicArray<T>& data) const = 0;

};

#endif // ARRAY_SEQUENCE_H
