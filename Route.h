#pragma once

#include "Graph.h"
#include "Sequence/ListSequence.h"

struct EdgePosition
{
    size_t node_index; // нода, из которой исходит ребро
    size_t edge_index; // индекс ребра в списке этой ноды
};

struct Route
{   
    ListSequence<EdgePosition> route;
    double D; // суммарная задержка
    double C; // пропускная способность маршрута 
    void add_edge(const EdgePosition& pos)
    {
        route.Prepend(pos); // в начало, потому что Мартинс идет от конца к началу маршрута
    }
};