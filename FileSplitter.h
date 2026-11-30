#pragma once

#include "Route.h"
#include "Sequence/DynamicArray.h"
#include "Sequence/ListSequence.h"

DynamicArray<double> split_file(double file_size, const ListSequence<Route>& routes);
