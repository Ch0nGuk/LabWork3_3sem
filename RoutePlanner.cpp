#include "RoutePlanner.h"

#include <cmath>
#include <memory>
#include <stdexcept>

#include "AVLTree/AVLTree.h"
#include "FileSplitter.h"
#include "MartinsSearch.h"

namespace
{
    struct RouteKey
    {
        double weight;
        std::size_t id;

        bool operator<(const RouteKey& other) const
        {
            if (weight != other.weight)
            {
                return weight > other.weight;
            }
            return id < other.id;
        }
    };
}

DeliveryPlan plan_routes(const Network& net, std::size_t start, std::size_t end, double file_size)
{
    if (start >= net.get_node_count() || end >= net.get_node_count())
    {
        throw std::out_of_range("Nodes out of range");
    }
    if (!std::isfinite(file_size) || file_size <= 0.0)
    {
        throw std::invalid_argument("File size must be positive and finite");
    }

    DeliveryPlan plan;
    if (start == end)
    {
        plan.status = PlanStatus::already_delivered;
        return plan;
    }

    Network working_net = net; // остатки меняем в копии сети
    AVLTree<RouteKey, Route> selected; // маршруты по весу и номеру выбора
    std::size_t next_id = 0;
    while (true) // на каждой итерации ищем кандидатов и выбираем один маршрут
    {
        const ListSequence<Route> candidates = MartinsAlgorithm(working_net, start, end);
        std::unique_ptr<IEnumerator<Route>> it(candidates.GetEnumerator());
        if (!it->MoveNext())
        {
            break;
        }

        std::unique_ptr<Route> best = std::make_unique<Route>(it->Current());
        double best_weight = best->C / best->D;
        while (it->MoveNext())
        {
            const Route& candidate = it->Current();
            const double weight = candidate.C / candidate.D;
            if (weight > best_weight) // при равном весе оставляем первого
            {
                *best = candidate;
                best_weight = weight;
            }
        }

        selected.insert(RouteKey{best_weight, next_id++}, *best);

        std::unique_ptr<IEnumerator<EdgePosition>> edges(best->route.GetEnumerator());
        while (edges->MoveNext())
        {
            const EdgePosition& pos = edges->Current();
            const Network::Edge& edge = working_net.get_edges(pos.node_index).Get(pos.edge_index);
            ChannelData updated = edge.weight;
            updated.capacity -= best->C; // вычитаем скорость выбранного маршрута
            working_net.add_edge(pos.node_index, edge.to_node, updated); // обновляем обе записи канала
        }
    }

    for (AVLTree<RouteKey, Route>::Iterator it = selected.begin(); it != selected.end(); ++it)
    {
        plan.routes.Append(it->value);
    }
    if (plan.routes.GetLength() > 0)
    {
        plan.parts = split_file(file_size, plan.routes); // делим файл после подбора маршрутов
        plan.status = PlanStatus::ready;
    }
    return plan;
}
