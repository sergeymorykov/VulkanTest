/*
    Fragment Shader - вычисляет цвет каждого пикселя
    
    Этот шейдер выполняет следующие основные задачи:
    1. Реализует модель освещения Phong (упрощенную версию)
    2. Поддерживает переключение между цветами вершин и текстурами
    3. Применяет затухание света по расстоянию
    4. Вычисляет финальный цвет пикселя с учетом освещения
    
    Модель освещения включает:
    - Ambient (окружающий свет) - базовое освещение без направления
    - Diffuse (диффузный свет) - зависит от угла между нормалью и светом
    - Attenuation (затухание) - свет ослабевает с расстоянием
    
    Поддерживаемые режимы рендеринга:
    - useTexture = 0: цвета вершин (разноцветные грани куба)
    - useTexture = 1 или 2: текстурирование (переключение по пробелу)
*/
#version 450

/*
    Uniform Buffer Object - данные для расчета освещения и выбора режима рендеринга
*/
layout(binding = 0) uniform UniformBufferObject {
    mat4 view;                // Матрица вида (не используется)
    mat4 proj;                // Матрица проекции (не используется)
    mat4 lightSpaceMatrix;    // Матрица света (не используется)
    vec3 lightPos;            // Позиция источника света
    vec3 viewPos;             // Позиция камеры (не используется)
    int useTexture;           // Режим рендеринга: 0=цвета, 1=текстура1, 2=текстура2
} ubo;

/*
    Текстурный сэмплер - для чтения цветов из текстуры
    Привязан к binding = 1, содержит текущую активную текстуру
*/
layout(binding = 1) uniform sampler2D texSampler;

/*
    Shadow Map сэмплер - для проверки теней
    Привязан к binding = 2, содержит depth map с точки зрения света
*/
layout(binding = 2) uniform sampler2D shadowMap;

/*
    Входные данные от vertex shader (интерполированные)
    Каждый пиксель получает значения, интерполированные между вершинами треугольника
*/
layout(location = 0) in vec3 fragColor;        // Интерполированный цвет вершины
layout(location = 1) in vec2 fragTexCoord;     // Интерполированные UV координаты
layout(location = 2) in vec3 fragNormal;       // Интерполированная нормаль (требует нормализации)
layout(location = 3) in vec3 fragPos;          // Позиция в локальных координатах
layout(location = 4) in vec3 fragWorldPos;     // Позиция в мировых координатах
layout(location = 5) in vec4 fragPosLightSpace; // Позиция в пространстве света (для теней)

/*
    Выходной цвет пикселя - результат работы fragment shader
    Этот цвет будет записан в framebuffer
*/
layout(location = 0) out vec4 outColor;

/*
    Функция для вычисления тени с использованием shadow map
    
    Параметры:
    - fragPosLightSpace: позиция фрагмента в пространстве света
    - normal: нормаль поверхности
    - lightDir: направление на источник света
    
    Возвращает: 0.0 если в тени, 1.0 если освещено (с PCF фильтрацией)
*/
float shadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir) {
    // Перспективное деление для получения нормализованных координат устройства [-1, 1]
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    
    // Преобразование в диапазон [0, 1] для сэмплирования shadow map
    projCoords = projCoords * 0.5 + 0.5;
    
    // Проверка, находится ли фрагмент в пределах shadow map
    if(projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || 
       projCoords.y < 0.0 || projCoords.y > 1.0)
        return 1.0;  // За пределами shadow map - считаем освещённым (нет тени)
    
    // Текущая глубина фрагмента от света
    float currentDepth = projCoords.z;
    
    // Bias для уменьшения shadow acne (артефактов тени)
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.002);
    
    // PCF (Percentage Closer Filtering) для мягких краёв теней
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for(int x = -1; x <= 1; ++x) {
        for(int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;
    
    return 1.0 - shadow;  // 1.0 = освещено, 0.0 = в тени
}

void main() {
    /*
        Настройка параметров освещения
        
        lightColor - цвет источника света (белый)
        ambientColor - цвет окружающего освещения (20% интенсивности)
        Ambient свет обеспечивает минимальную видимость объектов даже в "тени"
    */
    vec3 lightColor = vec3(1.0, 1.0, 1.0);    // Белый свет
    vec3 ambientColor = vec3(0.2, 0.2, 0.2);  // Окружающее освещение (20%)
    
    /*
        Расчет диффузного освещения (Lambertian reflection)
        
        Диффузное освещение зависит от угла между нормалью поверхности
        и направлением на источник света. Чем перпендикулярнее свет
        падает на поверхность, тем ярче она освещена.
    */
    
    // Вектор от текущего пикселя к источнику света
    vec3 lightDir = normalize(ubo.lightPos - fragWorldPos);
    
    // Нормализуем интерполированную нормаль (интерполяция может изменить длину)
    vec3 normal = normalize(fragNormal);
    
    /*
        Вычисление интенсивности диффузного света
        
        dot(normal, lightDir) - скалярное произведение, дает cos угла между векторами
        max(..., 0.0) - обрезаем отрицательные значения (свет не может быть отрицательным)
        
        Результат: 1.0 когда свет перпендикулярен поверхности, 0.0 когда параллелен
    */
    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = diff * lightColor * 1.5;  // Усиливаем диффузный свет
    
    /*
        Затухание света по расстоянию (Attenuation)
        
        Реальный свет ослабевает с расстоянием. Используем квадратичную формулу:
        attenuation = 1 / (constant + linear*d + quadratic*d²)
        
        Коэффициенты настроены для большой сцены:
        - constant = 1.0 (базовое затухание)
        - linear = 0.022 (слабое линейное затухание)
        - quadratic = 0.0019 (очень слабое квадратичное затухание)
    */
    float distance = length(ubo.lightPos - fragWorldPos);  // Расстояние до света
    float attenuation = 1.0 / (1.0 + 0.022 * distance + 0.0019 * distance * distance);
    
    // Применяем затухание к диффузному свету
    diffuse *= attenuation;
    
    /*
        Выбор базового цвета в зависимости от режима рендеринга
        
        useTexture = 0: используем цвета вершин (разноцветные грани)
        useTexture != 0: используем текстуру (сэмплируем по UV координатам)
    */
    vec3 baseColor;
    if (ubo.useTexture == 0) {
        // Режим цветов вершин - каждая грань куба имеет свой цвет
        baseColor = fragColor;
    } else {
        // Режим текстурирования - читаем цвет из текстуры
        // texture() выполняет билинейную фильтрацию для плавных переходов
        baseColor = texture(texSampler, fragTexCoord).rgb;
    }
    
    /*
        Вычисление тени с использованием shadow map
        Возвращает коэффициент от 0.0 (полная тень) до 1.0 (полное освещение)
    */
    float shadow = shadowCalculation(fragPosLightSpace, normal, lightDir);
    
    /*
        Финальное вычисление цвета пикселя
        
        Комбинируем все компоненты освещения:
        - ambientColor: окружающий свет (постоянный, не зависит от теней)
        - diffuse * shadow: направленный свет с затуханием и тенями
        
        Умножаем на baseColor для получения финального цвета.
        Alpha канал устанавливаем в 1.0 (полная непрозрачность)
    */
    vec3 finalColor = (ambientColor + diffuse * shadow) * baseColor;
    outColor = vec4(finalColor, 1.0);
}
