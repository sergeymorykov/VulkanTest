/*
    Vertex Shader - обрабатывает каждую вершину куба
    
    Этот шейдер выполняет следующие основные задачи:
    1. Трансформирует позиции вершин из локальных координат в экранные
    2. Вычисляет данные для освещения (нормали, мировые позиции)
    3. Передает атрибуты вершин в fragment shader для интерполяции
    
    Процесс трансформации координат:
    Local Space -> World Space -> View Space -> Clip Space -> Screen Space
    
    Используемые матрицы:
    - model: трансформация из локальных координат в мировые (вращение куба)
    - view: трансформация из мировых координат в координаты камеры
    - proj: перспективная проекция в нормализованные координаты устройства
*/
#version 450

/*
    Push Constants - данные, передаваемые для каждого draw call
    Используются для передачи индивидуальной модельной матрицы каждого куба
*/
layout(push_constant) uniform PushConstants {
    mat4 model;      // Матрица модели для текущего куба
} pushConstants;

/*
    Uniform Buffer Object - данные, одинаковые для всех вершин кадра
    Обновляется каждый кадр из CPU через updateUniformBuffer()
*/
layout(binding = 0) uniform UniformBufferObject {
    mat4 view;                // Матрица вида (позиция/поворот камеры)
    mat4 proj;                // Матрица проекции (перспектива)
    mat4 lightSpaceMatrix;    // Матрица для преобразования в пространство света (тени)
    vec3 lightPos;            // Позиция источника света в мировых координатах
    vec3 viewPos;             // Позиция камеры в мировых координатах
    int useTexture;           // Режим рендеринга (0=цвета, 1=текстура1, 2=текстура2)
} ubo;

/*
    Входные атрибуты вершин - данные из vertex buffer
    Каждая вершина содержит эти данные
*/
layout(location = 0) in vec3 inPosition;  // Позиция вершины в локальных координатах
layout(location = 1) in vec3 inColor;     // Цвет вершины (RGB)
layout(location = 2) in vec2 inTexCoord;  // UV координаты для текстурирования
layout(location = 3) in vec3 inNormal;    // Нормаль вершины для освещения

/*
    Выходные данные для fragment shader
    Эти значения будут интерполированы между вершинами треугольника
*/
layout(location = 0) out vec3 fragColor;        // Цвет вершины (для режима без текстур)
layout(location = 1) out vec2 fragTexCoord;     // UV координаты для сэмплирования текстуры
layout(location = 2) out vec3 fragNormal;       // Нормаль в мировых координатах (для освещения)
layout(location = 3) out vec3 fragPos;          // Позиция в локальных координатах
layout(location = 4) out vec3 fragWorldPos;     // Позиция в мировых координатах (для освещения)
layout(location = 5) out vec4 fragPosLightSpace; // Позиция в пространстве света (для теней)

void main() {
    /*
        Трансформация координат: Local -> World -> View -> Clip
        
        1. Local -> World: применяем матрицу модели из push constants
           Переводим вершину из локальных координат куба в мировые координаты сцены
           Включает вращение и смещение куба
    */
    vec4 worldPos = pushConstants.model * vec4(inPosition, 1.0);
    fragWorldPos = worldPos.xyz;  // Сохраняем для расчета освещения
    
    /*
        2. World -> View -> Clip: применяем матрицы вида и проекции
           - view: переводит в координаты камеры (учитывает поворот мыши)
           - proj: применяет перспективную проекцию
           
        gl_Position - встроенная переменная, финальная позиция вершины
        GPU использует её для растеризации треугольников
    */
    gl_Position = ubo.proj * ubo.view * worldPos;
    
    /*
        Передача атрибутов в fragment shader
        Эти значения будут интерполированы для каждого пикселя треугольника
    */
    fragColor = inColor;        // Цвет вершины (используется в режиме без текстур)
    fragTexCoord = inTexCoord;  // UV координаты для текстурирования
    
    /*
        Трансформация нормали в мировые координаты для освещения
        
        mat3(pushConstants.model) извлекает только вращательную/масштабную часть матрицы модели.
        Нормали не должны учитывать перемещение, только поворот и масштаб.
        normalize() гарантирует, что нормаль остаётся единичным вектором после трансформации.
    */
    fragNormal = normalize(mat3(pushConstants.model) * inNormal);
    fragPos = inPosition;  // Локальная позиция (может понадобиться для дополнительных вычислений)
    
    /*
        Вычисление позиции в пространстве света для shadow mapping
        Эта координата используется для сэмплирования shadow map в fragment shader
    */
    fragPosLightSpace = ubo.lightSpaceMatrix * worldPos;
}