#include "FileSplitter.h"

#include <cstddef>
#include <memory>

DynamicArray<double> split_file(double file_size, const ListSequence<Route>& routes)
{
    const std::size_t count = routes.GetLength();
    if (count == 0)
    {
        return {};
    }

    double total_weight = 0.0;
    std::unique_ptr<IEnumerator<Route>> it(routes.GetEnumerator());
    while (it->MoveNext())
    {
        const Route& route = it->Current();
        total_weight += route.C / route.D;
    }

    DynamicArray<double> parts(count, 0.0);
    it.reset(routes.GetEnumerator());
    for (std::size_t i = 0; it->MoveNext(); ++i)
    {
        const Route& route = it->Current();
        const double weight = route.C / route.D;
        parts[i] = file_size * (weight / total_weight);
    }
    return parts;
}
