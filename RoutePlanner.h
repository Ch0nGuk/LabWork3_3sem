#pragma once

#include <cstddef>

#include "Network.h"
#include "Route.h"
#include "Sequence/DynamicArray.h"
#include "Sequence/ListSequence.h"

enum class PlanStatus
{
    no_route,
    already_delivered,
    ready
};

struct DeliveryPlan
{
    ListSequence<Route> routes;
    DynamicArray<double> parts; // размеры частей в порядке маршрутов
    PlanStatus status = PlanStatus::no_route;
};

DeliveryPlan plan_routes(const Network& net, std::size_t start, std::size_t end, double file_size);
