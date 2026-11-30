#include "RoutePlanner.h"

#include <cstddef>
#include <iostream>
#include <memory>

int main()
{
    const std::size_t start = 0;
    const std::size_t end = 9;
    const double file_size = 100.0;
    Network net(10);

    // первый путь, суммарная задержка 5
    net.add_edge(start, 1, {1.0, 10.0});
    net.add_edge(1, 2, {1.0, 10.0});
    net.add_edge(2, 3, {1.0, 10.0});
    net.add_edge(3, 4, {1.0, 10.0});
    net.add_edge(4, end, {1.0, 10.0});

    // второй путь, суммарная задержка 20
    net.add_edge(start, 5, {4.0, 10.0});
    net.add_edge(5, 6, {4.0, 10.0});
    net.add_edge(6, 7, {4.0, 10.0});
    net.add_edge(7, 8, {4.0, 10.0});
    net.add_edge(8, end, {4.0, 10.0});

    const DeliveryPlan plan = plan_routes(net, start, end, file_size);
    if (plan.status != PlanStatus::ready)
    {
        std::cerr << "Маршруты не найдены\n";
        return 1;
    }

    std::cout << "Объём файла: " << file_size << '\n';
    for (std::size_t i = 0; i < plan.routes.GetLength(); ++i)
    {
        const Route& route = plan.routes.Get(i);
        std::cout << start;
        std::unique_ptr<IEnumerator<EdgePosition>> edges(route.route.GetEnumerator());
        while (edges->MoveNext())
        {
            const EdgePosition& pos = edges->Current();
            std::cout << " -> " << net.get_edges(pos.node_index).Get(pos.edge_index).to_node;
        }
        std::cout << ", задержка " << route.D << ", пропускная способность " << route.C
                  << ", часть файла " << plan.parts[i] << '\n';
    }
}
