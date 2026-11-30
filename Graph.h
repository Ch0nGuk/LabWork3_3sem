#pragma once

#include <cstddef>
#include <memory>


#include "Sequence/DynamicArray.h"
#include "Sequence/ListSequence.h"
#include "Sequence/IEnumerator.h"

template <class EdgeWeight>
class Graph
{
public:
    struct Edge
    {
        size_t to_node; // индекс вершины куда входит
        size_t reverse_index; // индекс ребра в списке вершины to_node
        EdgeWeight weight;
    };
    
private:
    struct Node
    {
        ListSequence<Edge> edges;
    };

    DynamicArray<Node> nodes;

public:
    Graph() = default;
    explicit Graph(size_t count) : nodes(count, Node{}) {}

    void add_edge(size_t index1, size_t index2, EdgeWeight weight)
    {
        if (index1 == index2) return;

        Node& v1 = nodes.Get(index1);
        Node& v2 = nodes.Get(index2);
        std::unique_ptr<IEnumerator<Edge>> it(v1.edges.GetEnumerator());

        for (size_t i = 0; it->MoveNext(); ++i)
        {
            if (index2 == it->Current().to_node) // ребро между этими вершинами уже есть
            {
                v1.edges.Get(i).weight = weight; // обновляем его вес в первой ноде
                size_t reverse_index = it->Current().reverse_index;
                v2.edges.Get(reverse_index).weight = weight; // обновили вес ребра во второй ноде
                return;
            }
        }

        size_t pos1 = v1.edges.GetLength();
        size_t pos2 = v2.edges.GetLength(); // это новые индексы ребер в v1 и v2
        v1.edges.Append(Edge{index2, pos2, weight});
        v2.edges.Append(Edge{index1, pos1, weight});

        return;
    }

    const ListSequence<Edge>& get_edges(size_t node_index) const 
    {
        return nodes.Get(node_index).edges;
    }

    size_t get_node_count() const 
    {
        return nodes.GetSize();
    }
    
};
