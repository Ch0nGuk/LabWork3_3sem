#pragma once

#include "Graph.h"


struct ChannelData
{
    double delay;
    double capacity;
};

using Network = Graph<ChannelData>;