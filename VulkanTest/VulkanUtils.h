#pragma once

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <vector>
#include <optional>
#include <string>

// Структура для информации о семействах очередей
/*
    Видеокарта - это фабрика, у которой есть разные рабочие станции ("очереди"):
        Одна рисует графику (graphics)
        Другая отправляет картинку на экран (present)
    Эта структура запоминает номера этих станций

    isComplete нужен для проверки того, что обе очереди существуют
*/
struct QueueFamilyIndices {
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete();
};

// Структура для деталей поддержки swap chain
/*
    Когда приложение рисует кадр, оно не сразу показывает его на экране,
    а сначала сохраняет его в буфер (как черновик). Потом быстро "меняет" (swap)
    черновик на экране - отсюда название swap chain.

    Эта структура хранит:
        Возможности видеокарты: сколько буферов можно использовать, размеры и т.д.
        
        Форматы изображений: например, RGB или RGBA, 8 бит на канал и т.д.
        
        Режимы отображения: как часто обновляется экран (например, "ждать вертикальной синхронизации"
    или "показывать сразу")
*/
struct SwapChainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

// Утилиты для работы с Vulkan
class VulkanUtils {
public:
    // Чтение файла
    /*
        Используется для чтения файла с шейдерами, так как в Vulkan API в отличие от OpenGL
        не компелирует GLSL на лету, а использует SPIR-V, который представляет собой файл
        в бинарном формате, что делает его не зависимы от драйвера и платформы. SPIR-V - это
        скомпилированный GLSL файл 
    */
    static std::vector<char> readFile(const std::string& filename);
    
    // Debug callback для validation layers
    /*
        Vulkan может подключать слои проверки (validation layers) - это как "режим разработчика",
        который ловит ошибки: "Ты забыл создать буфер!", "Неправильный формат!" и т.д.

        Эта функция - слушатель, который получает такие сообщения и выводит их в консоль
        
        VKAPI_ATTR - макрос используемый для указания атрибутов функции, зависящих от платформ
        VKAPI_CALL - макрос для соглашения о вызове функции. Соглашение о вызове определяет, как
        функция получает аргументы и возвращает результат на уровне машинного кода
    */
    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);

    // Функции для работы с debug messenger
    /*
        Эти функции нужны, потому что Vulkan не предоставляет стандартного способа создать систему
        отладки - её нужно "доставать вручную" из библиотеки

        Vulkan позовляет загружать функции по имени (как плагины)
        Эти функции ищут в Vulkan специальные функции: vkCreateDebugUtilsMessengerEXT и
        vkCreateDebugUtilsMessengerEXT.
        Если нашли - вызывают их.
        Если нет - возвращают ошибку (VK_ERROR_EXTENSION_NOT_PRESENT)

        pCreateInfo — указатель на структуру с настройками: какие типы сообщений слушать, callback-функция и т.д.
        pAllocator — необязательный указатель на кастомный аллокатор памяти (обычно nullptr).
        pDebugMessenger — выходной параметр: сюда запишется созданный хендл мессенджера.
    */
    static VkResult CreateDebugUtilsMessengerEXT(
        VkInstance instance,
        const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
        const VkAllocationCallbacks* pAllocator,
        VkDebugUtilsMessengerEXT* pDebugMessenger);

    static void DestroyDebugUtilsMessengerEXT(
        VkInstance instance,
        VkDebugUtilsMessengerEXT debugMessenger,
        const VkAllocationCallbacks* pAllocator);
};
