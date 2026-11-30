#include "MartinsSearch.h"
#include <limits>
#include <memory>
#include <stdexcept>
#include "Graph.h"


ListSequence<Route> MartinsAlgorithm(const Network& net, size_t start, size_t end)
{
    if (start >= net.get_node_count() || end >= net.get_node_count())
    {
        throw std::out_of_range("Nodes out of range");
    }

    PriorityQueue<LabelKey, std::shared_ptr<Label>> queue;
    using VertexLabels = AVLTree<double, std::shared_ptr<Label>>;
    DynamicArray<VertexLabels> nodes_labels(net.get_node_count(), VertexLabels{});

    std::shared_ptr<Label> start_label = std::make_shared<Label>(
        start, 
        0 /* D */, 
        std::numeric_limits<double>::infinity() /* C */,
        nullptr, /* previous */
        0, /* incoming_edge*/
        0 /* id метки */
    );
    
    queue.Enqueue(start_label, LabelKey{0.0, std::numeric_limits<double>::infinity(), 0});
    nodes_labels[start].insert(0.0, start_label);
    size_t next_id = 1;

    while (!queue.IsEmpty())
    {
        std::shared_ptr<Label> label = queue.Dequeue();
        size_t node_index = label->node_index;
        const ListSequence<Network::Edge>& current_node_edges = net.get_edges(node_index);
        std::unique_ptr<IEnumerator<Network::Edge>> edges(current_node_edges.GetEnumerator());
        for (std::size_t edge_index = 0; edges->MoveNext(); ++edge_index)
        {
            const Network::Edge& edge = edges->Current();
            if (edge.weight.capacity <= 0.0)
            {
                continue;
            }

            std::shared_ptr<Label> candidat = std::make_shared<Label>(
                edge.to_node, 
                label->D + edge.weight.delay,
                std::min(label->C, edge.weight.capacity),
                label, /* previous */
                edge_index,
                next_id++
            );

            VertexLabels& neighbor_labels = nodes_labels[candidat->node_index]; // дерево меток конкретной вершины
            bool mogged = false;
            for (VertexLabels::Iterator it = neighbor_labels.begin(); it != neighbor_labels.end(); ++it)
            {
                const Label& current = *it->value;
                if (current.D <= candidat->D && current.C >= candidat->C)
                {
                    mogged = true;
                    break;
                }
            }

            if (mogged)
            {
                continue;
            }

            ListSequence<LabelKey> removed_index; // список меток, которые были моггнуты и их надо удалить
            for (VertexLabels::Iterator it = neighbor_labels.begin(); it != neighbor_labels.end(); ++it)
            {
                const Label& current = *it->value;
                if (current.C <= candidat->C && current.D >= candidat->D
                    && (current.C < candidat->C || current.D > candidat->D))
                {
                    removed_index.Append(LabelKey{current.D, current.C, current.id});
                }
            }
            std::unique_ptr<IEnumerator<LabelKey>> keys(removed_index.GetEnumerator());
            for (size_t i = 0; keys->MoveNext(); ++i)
            {
                neighbor_labels.remove(keys->Current().D);
                queue.RemoveByKey(keys->Current());
            }
            neighbor_labels.insert(candidat->D, candidat); // добавляем метку в метки вершины
            queue.Enqueue(candidat, LabelKey{candidat->D, candidat->C, candidat->id}); // добавляем метку в очередь
        }
    }
    

    ListSequence<Route> routes; // список оптимальных маршрутов
    for (VertexLabels::Iterator it = nodes_labels[end].begin(); it != nodes_labels[end].end(); ++it)
    {
        // идем по всем оставшимся меткам вершины end
        const Label* current = it->value.get();
        Route route{.route = {}, .D = current->D, .C = current->C};
        while (current->previous)
        {
            route.add_edge(EdgePosition{current->previous->node_index, current->incoming_edge});
            current = current->previous.get();
        }
        routes.Append(route);
    }
    return routes;
}
