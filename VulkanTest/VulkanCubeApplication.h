#pragma once
/*
    отключает предупреждения Microsoft о "небезопасных" функциях
*/
#define _CRT_SECURE_NO_WARNINGS
/*
    говорим о том, что GLFW должна использовать Vulkan. По умолчанию OpenGL
*/
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
/*
    для использования радиан в место градусов
*/
#define GLM_FORCE_RADIANS
/*
    настраиваем грубину от 0 до 1 (в старых API используется от -1 до 1)
*/
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Vertex.h"
#include "VulkanUtils.h"
#include <vector>
#include <array>

class VulkanCubeApplication {
public:
    void run();

private:
    /*
        указатель на окно, созданное GLFW. Через него программа общается с ОС
    */
    GLFWwindow* window;

    VkInstance instance;
    VkDebugUtilsMessengerEXT debugMessenger;
    /*
        нужен для связки между окном (GLFW) и Vulkan
    */
    VkSurfaceKHR surface;

    /*
        выбранная видеокарта
        VK_NULL_HANDLE - "пока не выбрано"
    */
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    /*
        используется как интерфейс для взаимодействия с видеокартой
    */
    VkDevice device;
    /*
        очередь для отрисовки
    */
    VkQueue graphicsQueue;
    /*
        очередь для вывода кадра на экран
    */
    VkQueue presentQueue;

    /*
        "Цепочка буферов" - позволяет плавно показывать кадры без мигания (один кадр рисуется, другой уже на экране)
    */
    VkSwapchainKHR swapChain;
    /*
        Список изображений (кадров) внутри swap chain
    */
    std::vector<VkImage> swapChainImages;
    /*
        Формат пикселей (например, RGBA 8 бит на канал)
    */
    VkFormat swapChainImageFormat;
    /*
        Представления изображений - нужны, чтобы Vulkan знал, как интерпретировать память (как цвет, глубину и т.д.)
    */
    VkExtent2D swapChainExtent;
    std::vector<VkImageView> swapChainImageViews;
    /*
        Буфер кадров необходим для объединения цвета, глубины и других данных для одного кадра
    */
    std::vector<VkFramebuffer> swapChainFramebuffers;

    /*
        Описывает, как будет происходить рисование: какие буферы использовать, как очищать их и т.д.
    */
    VkRenderPass renderPass;
    VkRenderPass shadowRenderPass;  // Render pass для shadow map
    /*
        Описывает, как осуществляется передача шейдеров
    */
    VkDescriptorSetLayout descriptorSetLayout;
    /*
        Набор правил: какие шейдеры использовать, как рисовать примитивы
    */
    VkPipelineLayout pipelineLayout;
    VkPipeline graphicsPipeline;
    VkPipelineLayout shadowPipelineLayout;  // Pipeline layout для shadow map
    VkPipeline shadowPipeline;              // Pipeline для рендеринга shadow map

    /*
        место, где создаются командные буферы
    */
    VkCommandPool commandPool;

    /*
        Ресурсы для буфера глубины. Необходим, чтобы куб не "прорисовывался сквозь себя"
    */
    VkImage depthImage;
    VkDeviceMemory depthImageMemory;
    VkImageView depthImageView;
    
    /*
        Ресурсы для Shadow Map - depth texture с точки зрения источника света
    */
    VkImage shadowImage;
    VkDeviceMemory shadowImageMemory;
    VkImageView shadowImageView;
    VkSampler shadowSampler;
    VkFramebuffer shadowFramebuffer;
    const uint32_t SHADOW_MAP_SIZE = 2048;  // Разрешение shadow map

    /*
        Две текстуры, загружаемые из файлов, и всё, что нужно, чтобы их использовать
    */
    VkImage textureImage1;
    VkDeviceMemory textureImageMemory1;
    VkImageView textureImageView1;
    
    VkImage textureImage2;
    VkDeviceMemory textureImageMemory2;
    VkImageView textureImageView2;
    
    /*
        Настройки, как применять текстуру: растягивать? повторять? сглаживать?
    */
    VkSampler textureSampler;

    /*
        Буферы для данных куба:
            vertexBuffer - координаты вершин
            indexBuffer - индексы граней
    */
    VkBuffer vertexBuffer;
    VkDeviceMemory vertexBufferMemory;
    VkBuffer indexBuffer;
    VkDeviceMemory indexBufferMemory;
    
    /*
        Буферы для данных плоскости (зелёный прямоугольник снизу):
            planeVertexBuffer - координаты вершин плоскости
            planeIndexBuffer - индексы граней плоскости
    */
    VkBuffer planeVertexBuffer;
    VkDeviceMemory planeVertexBufferMemory;
    VkBuffer planeIndexBuffer;
    VkDeviceMemory planeIndexBufferMemory;

    // Push Constants для передачи модельной матрицы каждого куба
    /*
        model - положение/поворот куба
        Передается отдельно для каждого draw call
    */
    struct PushConstants {
        alignas(16) glm::mat4 model;
    };

    // Uniform Buffer Object для передачи данных в шейдеры
    /*
        view - положение камеры
        proj - проекция (перспектива)
        lightSpaceMatrix - матрица для преобразования в пространство света (для теней)
        lightPos - где источник света
        viewPos - где находиться камера (для освещения)
        useTexture - какой режим отображения (0, 1, 2)
        alignas - выравнивание памяти, чтобы GPU мог быстро читать данные
    */
    struct UniformBufferObject {
        alignas(16) glm::mat4 view;
        alignas(16) glm::mat4 proj;
        alignas(16) glm::mat4 lightSpaceMatrix;  // Матрица света для shadow mapping
        alignas(16) glm::vec3 lightPos;
        alignas(16) glm::vec3 viewPos;
        alignas(4) int useTexture;
    };
    
    /*
        массивы uniform-буферов (по одному на каждый "кадр в полёте"), их память и указатели на CPU-память для записи
    */
    std::vector<VkBuffer> uniformBuffers;
    std::vector<VkDeviceMemory> uniformBuffersMemory;
    std::vector<void*> uniformBuffersMapped;
    
    /*
        память для дескрипторов
    */
    VkDescriptorPool descriptorPool;
    /*
        наборы, связывающие текстуры и uniform-буферы с шейдерами
    */
    std::vector<VkDescriptorSet> descriptorSets1;  // Для первой текстуры
    std::vector<VkDescriptorSet> descriptorSets2;  // Для второй текстуры

    /*
        Командные буферы - списки команд для видеокарты ("нарисуй куб")
    */
    std::vector<VkCommandBuffer> commandBuffers;

    /*
        Объекты синхронизации:
            Семафоры - "ждите, пока изображение будет готово / рендеринг закончится"
            Fence - "ждите, пока видеокарта завершит работу"            
    */
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkFence> inFlightFences;
    uint32_t currentFrame = 0;

    /*
        Нужет для отслеживание изменения размера окна, что понять нужно ли пересоздать swap chain
    */
    bool framebufferResized = false;

    // Режим отрисовки: 0 = цвета, 1 = текстура1, 2 = текстура2
    int renderMode = 0;
    
    // Орбитальная система камеры - вращение вокруг центра сцены
    glm::vec3 cameraTarget = glm::vec3(0.0f, -1.0f, 0.0f);  // Центр вращения (центр плоскости)
    glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
    
    // Параметры орбитальной камеры (сферические координаты)
    float cameraRadius = 6.0f;      // Расстояние от центра (зум)
    float cameraTheta = 45.0f;      // Угол по горизонтали (азимут) в градусах
    float cameraPhi = 30.0f;        // Угол по вертикали (возвышение) в градусах
    
    // Ограничения для камеры
    float minRadius = 2.0f;         // Минимальное расстояние
    float maxRadius = 15.0f;        // Максимальное расстояние
    float minPhi = 5.0f;            // Минимальный угол возвышения (не смотреть снизу вверх слишком сильно)
    float maxPhi = 85.0f;           // Максимальный угол возвышения (не смотреть прямо сверху)
    
    // Вычисленная позиция камеры (обновляется из сферических координат)
    glm::vec3 cameraPos = glm::vec3(0.0f);
    
    float lastX = 400.0f; // Последняя позиция мыши X
    float lastY = 300.0f; // Последняя позиция мыши Y
    bool firstMouse = true;
    bool leftMousePressed = false; // Состояние левой кнопки мыши

    const uint32_t WIDTH = 1200;
    const uint32_t HEIGHT = 800;
    const int MAX_FRAMES_IN_FLIGHT = 2; // Параллельное число кадров

    /*
        Слои отладки для нахождения ошибок в коде Vulkan
    */
    const std::vector<const char*> validationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };

    /*
        Расширения устройства
        VK_KHR_SWAPCHAIN_EXTENSION_NAME - без swap chain нельзя рисовать в окне
    */
    const std::vector<const char*> deviceExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

#ifdef NDEBUG
    const bool enableValidationLayers = false;
#else
    const bool enableValidationLayers = true;
#endif

    // Инициализация
    /*
        initWindow - создает окно
        initVulkan - инициализирует Vulkan
        mainLoop - отрисовка кадра
        cleanup - удаление всего
    */
    void initWindow();
    void initVulkan();
    void mainLoop();
    void cleanup();

    /*
        Callback функции для обработки событий окна и пользовательского ввода
    */
    /*
        вызывается при изменении размера окна, устанавливает флаг для пересоздания swap chain
    */
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);
    /*
        обрабатывает нажатия клавиш (например, пробел для переключения режимов отрисовки)
    */
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    /*
        обрабатывает движение мыши для поворота камеры
    */
    static void mouseCallback(GLFWwindow* window, double xpos, double ypos);
    /*
        обрабатывает нажатия кнопок мыши (левая кнопка для активации поворота камеры)
    */
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    /*
        обрабатывает прокрутку колеса мыши для зума камеры
    */
    static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset);
    
    /*
        Методы для работы с орбитальной камерой
    */
    /*
        обрабатывает смещение мыши и обновляет углы орбитальной камеры (theta, phi)
    */
    void processMouseMovement(float xoffset, float yoffset);
    /*
        обрабатывает зум (изменение радиуса)
    */
    void processMouseScroll(float yoffset);
    /*
        пересчитывает позицию камеры из сферических координат
    */
    void updateCameraPosition();

    /*
        Создание Vulkan объектов
    */
    /*
        создает экземпляр Vulkan с необходимыми расширениями и слоями валидации
    */
    void createInstance();
    /*
        заполняет структуру для создания debug messenger (отладочные сообщения)
    */
    void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);
    /*
        настраивает debug messenger для получения сообщений об ошибках Vulkan
    */
    void setupDebugMessenger();
    /*
        создает поверхность для отрисовки, связывающую Vulkan с окном GLFW
    */
    void createSurface();
    /*
        выбирает подходящую видеокарту из доступных физических устройств
    */
    void pickPhysicalDevice();
    /*
        создает логическое устройство и получает очереди для команд
    */
    void createLogicalDevice();
    /*
        создает цепочку буферов для плавной смены кадров без мигания
    */
    void createSwapChain();
    /*
        создает представления изображений для swap chain
    */
    void createImageViews();
    /*
        описывает процесс рендеринга: какие буферы использовать, как их очищать
    */
    void createRenderPass();
    /*
        создает layout для descriptor sets (описывает ресурсы для шейдеров)
    */
    void createDescriptorSetLayout();
    /*
        создает графический pipeline: шейдеры, настройки растеризации, смешивания
    */
    void createGraphicsPipeline();
    /*
        создает framebuffer для каждого изображения в swap chain
    */
    void createFramebuffers();
    /*
        создает пул для выделения командных буферов
    */
    void createCommandPool();
    /*
        создает буфер глубины для корректного отображения 3D объектов
    */
    void createDepthResources();
    /*
        создает shadow map (depth texture) с точки зрения источника света
    */
    void createShadowResources();
    /*
        создает render pass для shadow map
    */
    void createShadowRenderPass();
    /*
        создает pipeline для рендеринга в shadow map
    */
    void createShadowPipeline();
    /*
        загружает текстуры из файлов и создает изображения в памяти GPU
    */
    void createTextureImages();
    /*
        создает представления для текстурных изображений
    */
    void createTextureImageViews();
    /*
        загружает одну текстуру из файла и создает VkImage с памятью
    */
    void createTextureImage(const std::string& filename, VkImage& image, VkDeviceMemory& imageMemory);
    /*
        создает sampler для настройки фильтрации и повторения текстур
    */
    void createTextureSampler();
    /*
        создает буфер с данными вершин куба
    */
    void createVertexBuffer();
    /*
        создает буфер с индексами граней куба
    */
    void createIndexBuffer();
    /*
        создает буфер с данными вершин плоскости
    */
    void createPlaneVertexBuffer();
    /*
        создает буфер с индексами граней плоскости
    */
    void createPlaneIndexBuffer();
    /*
        создает uniform буферы для передачи матриц и параметров в шейдеры
    */
    void createUniformBuffers();
    /*
        обновляет данные в uniform буфере для текущего кадра
    */
    void updateUniformBuffer(uint32_t currentImage);
    /*
        создает пул дескрипторов для выделения descriptor sets
    */
    void createDescriptorPool();
    /*
        создает descriptor sets, связывающие ресурсы с шейдерами
    */
    void createDescriptorSets();
    /*
        создает командные буферы с командами рисования
    */
    void createCommandBuffers();
    /*
        создает объекты синхронизации: семафоры и fence для координации GPU/CPU
    */
    void createSyncObjects();

    /*
        Вспомогательные методы
    */
    /*
        проверяет доступность слоев валидации на системе
    */
    bool checkValidationLayerSupport();
    /*
        возвращает список необходимых расширений для Vulkan instance
    */
    std::vector<const char*> getRequiredExtensions();
    /*
        проверяет подходит ли физическое устройство для наших нужд
    */
    bool isDeviceSuitable(VkPhysicalDevice device);
    /*
        проверяет поддержку необходимых расширений устройством
    */
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);
    /*
        находит индексы семейств очередей (графика, презентация)
    */
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);
    /*
        получает детали поддержки swap chain устройством
    */
    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);
    /*
        выбирает оптимальный формат поверхности из доступных
    */
    VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats);
    /*
        выбирает режим презентации (V-Sync, тройная буферизация и т.д.)
    */
    VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes);
    /*
        выбирает разрешение swap chain в зависимости от возможностей окна
    */
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities);
    /*
        создает модуль шейдера из скомпилированного SPIR-V кода
    */
    VkShaderModule createShaderModule(const std::vector<char>& code);
    /*
        находит подходящий формат для буфера глубины
    */
    VkFormat findDepthFormat();
    /*
        находит поддерживаемый формат из списка кандидатов
    */
    VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags features);
    /*
        проверяет содержит ли формат компонент stencil
    */
    bool hasStencilComponent(VkFormat format);
    /*
        создает представление изображения для использования в шейдерах
    */
    VkImageView createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags);
    /*
        создает изображение в памяти GPU с заданными параметрами
    */
    void createImage(uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties, VkImage& image, VkDeviceMemory& imageMemory);
    /*
        находит подходящий тип памяти GPU для буфера или изображения
    */
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
    /*
        освобождает ресурсы swap chain при изменении размера окна
    */
    void cleanupSwapChain();
    /*
        пересоздает swap chain при изменении размера окна
    */
    void recreateSwapChain();
    /*
        изменяет layout изображения для подготовки к операциям (копирование, рендеринг)
    */
    void transitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout);
    /*
        копирует данные из буфера в изображение
    */
    void copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height);
    /*
        создает буфер в памяти GPU с заданными свойствами
    */
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& bufferMemory);
    /*
        копирует данные из одного буфера в другой
    */
    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
    /*
        начинает запись одноразового командного буфера
    */
    VkCommandBuffer beginSingleTimeCommands();
    /*
        завершает и выполняет одноразовый командный буфер
    */
    void endSingleTimeCommands(VkCommandBuffer commandBuffer);
    /*
        записывает команды рисования в командный буфер
    */
    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    /*
        отрисовывает один кадр: получает изображение, записывает команды, отправляет на экран
    */
    void drawFrame();
};
