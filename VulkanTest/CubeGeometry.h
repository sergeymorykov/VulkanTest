#pragma once

#include "Vertex.h"
#include <vector>

// Данные геометрии куба
class CubeGeometry {
public:
    // Вершины куба с разными цветами для каждой грани
    static const std::vector<Vertex> vertices;
    
    // Индексы для формирования квадратных граней из треугольников
    static const std::vector<uint16_t> indices;
};
