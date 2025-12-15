#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <array>

// Структура вершины куба
struct Vertex {
    glm::vec3 pos;      // Позиция
    glm::vec3 color;    // Цвет
    glm::vec2 texCoord; // UV-координаты
    glm::vec3 normal;   // Нормаль для освещения

    // Описание атрибутов вершины для Vulkan
    static VkVertexInputBindingDescription getBindingDescription();
    static std::array<VkVertexInputAttributeDescription, 4> getAttributeDescriptions();
};
