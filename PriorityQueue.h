#pragma once

#include <cstddef>
#include <stdexcept>

#include "Sequence/ListSequence.h"
#include "Sequence/Sequence.h"
#include "AVLTree/AVLTree.h"
#include "AVLTree/StandartTraversal.h"


template <class P, class T>
class PriorityQueue : public Sequence<T>
{
private:
    AVLTree<P, T> tree;

    class QueueEnumerator : public IEnumerator<T>
    {
    private:
        using Iterator = typename AVLTree<P, T>::Iterator;

        Iterator current;
        Iterator end;
        bool started = false;

    public:
        explicit QueueEnumerator(const AVLTree<P, T>& source)
            : current(source.begin()), end(source.end()) {}

        bool MoveNext() override
        {
            if (started && current != end)
            {
                ++current;
            }
            started = true;
            return current != end;
        }

        const T& Current() const override
        {
            if (!started || current == end)
            {
                throw std::out_of_range("Enumerator has no current element");
            }
            return current->value;
        }
    };

    ListSequence<T> to_list() const
    {
        ListSequence<T> result;
        QueueEnumerator enumerator(tree);
        while (enumerator.MoveNext())
        {
            result.Append(enumerator.Current());
        }
        return result;
    }

    const T& GetFirst() const override
    {
        const typename AVLTree<P, T>::Iterator it = tree.begin();
        if (it == tree.end())
        {
            throw std::out_of_range("Queue is empty");
        }
        return it->value;
    }

    const T& GetLast() const override
    {
        using Tree = AVLTree<P, T>;
        using Traversal = typename Tree::StandartTraversal;

        const typename Tree::Iterator it = tree.begin(Traversal{Tree::Order::PKL});
        if (it == tree.end())
        {
            throw std::out_of_range("Queue is empty");
        }
        return it->value;
    }
    const T& Get(std::size_t index) const override
    {
        if (index >= tree.size())
        {
            throw std::out_of_range("Index out of range");
        }

        typename AVLTree<P, T>::Iterator it = tree.begin();
        for (size_t i = 0; i < index; ++i)
        {
            ++it;
        }

        return it->value;
    }

    std::size_t GetLength() const override
    {
        return tree.size();
    }

    Sequence<T>* Append(const T& item) override
    {
        return AppendInternal(item);
    }

    Sequence<T>* Prepend(const T& item) override
    {
        return PrependInternal(item);
    }

    Sequence<T>* InsertAt(std::size_t index, const T& item) override
    {
        return InsertAtInternal(index, item);
    }

    Sequence<T>* AppendInternal(const T&) override
    {
        throw std::logic_error("Use Enqueue with an explicit priority");
    }

    Sequence<T>* PrependInternal(const T& item) override
    {
        throw std::logic_error("Use Enqueue with an explicit priority");
    }

    Sequence<T>* InsertAtInternal(std::size_t, const T&) override
    {
        throw std::logic_error("Priority queue does not support insertion by index");
    }

    Sequence<T>* Concat(const Sequence<T>& other) const override
    {
        return to_list().Concat(other);
    }

    Sequence<T>* Slice(std::size_t start_index, std::size_t count) const override
    {
        return to_list().Slice(start_index, count);
    }

    Sequence<T>* Slice(
        std::size_t start_index, std::size_t count, const Sequence<T>& replacement) const override
    {
        return to_list().Slice(start_index, count, replacement);
    }

    IEnumerator<T>* GetEnumerator() const override
    {
        return new QueueEnumerator(tree);
    }

    Sequence<T>* Instance() override
    {
        return this;
    }

    Sequence<T>* GetSubsequence(std::size_t start_index, std::size_t end_index) const override
    {
        return to_list().GetSubsequence(start_index, end_index);
    }

    Sequence<T>* Where(bool (*predicate)(T)) const override
    {
        return to_list().Where(predicate);
    }

public:
    PriorityQueue() = default;
    explicit PriorityQueue(const AVLTree<P, T>& source_tree) : tree(source_tree) {}

    const T& Peek(size_t index) const
    {
        return Get(index);
    }
    const T& PeekFirst() const
    {
        return GetFirst();
    }
    const T& PeekLast() const
    {
        return GetLast();
    }
    void Enqueue(T item, P priority)
    {
        tree.insert(priority, item);
    }
    T Dequeue()
    {
        const typename AVLTree<P, T>::Iterator it = tree.begin();
        if (it == tree.end())
        {
            throw std::out_of_range("Queue is empty");
        }
        T value = it->value;
        P priority = it->key;
        tree.remove(priority);
        return value;
    }
    void RemoveByKey(const P& key)
    {
        if (tree.contains(key))
        {
            tree.remove(key);
        }
    }
    bool IsEmpty() const
    {
    return tree.is_empty();
    }
};

