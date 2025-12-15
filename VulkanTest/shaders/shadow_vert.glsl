/*
    Shadow Vertex Shader - рендерит геометрию с точки зрения света
    
    Этот шейдер используется для создания shadow map (карты теней).
    Он очень простой - только трансформирует вершины в пространство света.
*/
#version 450

// Push Constants для модельной матрицы
layout(push_constant) uniform PushConstants {
    mat4 model;      // Матрица модели для текущего объекта
} pushConstants;

// Uniform Buffer - используем тот же UBO что и в основном шейдере
layout(binding = 0) uniform UniformBufferObject {
    mat4 view;                // Не используется в shadow pass
    mat4 proj;                // Не используется в shadow pass
    mat4 lightSpaceMatrix;    // Матрица view*projection от источника света
    vec3 lightPos;            // Не используется
    vec3 viewPos;             // Не используется
    int useTexture;           // Не используется
} ubo;

// Входные атрибуты - только позиция нужна для depth, но остальные нужны для совместимости
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;     // Не используется
layout(location = 2) in vec2 inTexCoord;  // Не используется
layout(location = 3) in vec3 inNormal;    // Не используется

void main() {
    // Трансформируем позицию в пространство света
    gl_Position = ubo.lightSpaceMatrix * pushConstants.model * vec4(inPosition, 1.0);
}
