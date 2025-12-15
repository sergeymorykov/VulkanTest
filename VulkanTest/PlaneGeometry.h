#pragma once

#include "Vertex.h"
#include <vector>

// Геометрия плоскости (большой зелёный прямоугольник снизу)
class PlaneGeometry {
public:
    // Вершины плоскости - большой зелёный прямоугольник
    static const std::vector<Vertex> vertices;
    
    // Индексы для формирования плоскости из двух треугольников
    static const std::vector<uint16_t> indices;
};

