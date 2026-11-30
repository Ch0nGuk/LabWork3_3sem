#pragma once

#include "Graph.h"
#include "Sequence/DynamicArray.h"
#include "Sequence/ListSequence.h"
#include "PriorityQueue.h"
#include "AVLTree/AVLTree.h"
#include "Network.h"
#include "Route.h"


struct Label
{
    size_t node_index;
    double D; // суммарная задержка со старта вершины
    double C; // пропускная способность на пройденных ребрах
    std::shared_ptr<Label> previous; // указатель на предыдущую метку
    size_t incoming_edge; // входящее ребро для восстановления маршрута
    size_t id; // айди метки
};

struct LabelKey
{
    double D;
    double C; 
    std::size_t id; 
    bool operator<(const LabelKey& other) const
    {
        if (D < other.D) return true;
        else if (D > other.D) return false;
        else
        {
            if (C > other.C) return true;
            else if (C < other.C) return false;
            else
            {
                return id < other.id;
            }
        }
    }
};

ListSequence<Route> MartinsAlgorithm(const Network& net, 
                            size_t start /* id вершины откуда стартуем*/, 
                            size_t end /* id вершины куда идем*/);