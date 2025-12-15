#include "VulkanCubeApplication.h"
#include "CubeGeometry.h"
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <set>

/*
    Создание Vulkan instance с проверкой расширений
    
    Этот метод выполняет следующие шаги:
    1. Проверяет доступность validation layers (если включены в debug режиме)
    2. Заполняет структуру VkApplicationInfo с информацией о приложении:
       - Название приложения и версия
       - Название движка (в нашем случае "No Engine")
       - Версия API Vulkan (1.0)
    3. Получает список необходимых расширений (GLFW + debug расширения)
    4. Настраивает validation layers если включен debug режим:
       - Добавляет слои валидации в createInfo
       - Настраивает debug messenger для получения сообщений во время создания instance
    5. Создает Vulkan instance с помощью vkCreateInstance()
    6. В случае ошибки выбрасывает исключение
*/
void VulkanCubeApplication::createInstance() {
    // Проверяем доступность validation layers если они запрошены
    if (enableValidationLayers && !checkValidationLayerSupport()) {
        throw std::runtime_error("validation layers requested, but not available!");
    }

    // Заполняем информацию о приложении
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Vulkan Cube";                    // Название приложения
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);       // Версия приложения
    appInfo.pEngineName = "No Engine";                           // Используемый движок
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);           // Версия движка
    appInfo.apiVersion = VK_API_VERSION_1_0;                     // Версия Vulkan API

    // Заполняем основную структуру для создания instance
    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    // Получаем список необходимых расширений (GLFW + debug если нужно)
    auto extensions = getRequiredExtensions();
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    // Настраиваем validation layers и debug messenger для debug режима
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
    if (enableValidationLayers) {
        // Включаем validation layers
        createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
        createInfo.ppEnabledLayerNames = validationLayers.data();

        // Настраиваем debug messenger для получения сообщений во время создания instance
        populateDebugMessengerCreateInfo(debugCreateInfo);
        createInfo.pNext = (VkDebugUtilsMessengerCreateInfoEXT*) &debugCreateInfo;
    } else {
        // В release режиме validation layers отключены
        createInfo.enabledLayerCount = 0;
        createInfo.pNext = nullptr;
    }

    // Создаем Vulkan instance
    if (vkCreateInstance(&createInfo, nullptr, &instance) != VK_SUCCESS) {
        throw std::runtime_error("failed to create instance!");
    }
}

/*
    Заполняет структуру с настройками debug messenger для получения отладочных сообщений
    
    Этот метод настраивает параметры debug messenger:
    1. Устанавливает тип структуры VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT
    2. Настраивает уровни серьезности сообщений (verbose, warning, error)
    3. Настраивает типы сообщений (общие, валидация, производительность)
    4. Устанавливает callback функцию для обработки сообщений
    
    Используется как при создании instance, так и при создании отдельного debug messenger
*/
void VulkanCubeApplication::populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
    createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    
    // Настраиваем уровни серьезности сообщений, которые мы хотим получать
    createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |  // Подробная информация
                               VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |    // Предупреждения
                               VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;       // Ошибки
    
    // Настраиваем типы сообщений, которые мы хотим получать
    createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |      // Общие сообщения
                           VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |     // Сообщения валидации
                           VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;     // Сообщения о производительности
    
    // Устанавливаем callback функцию, которая будет вызываться при получении сообщений
    createInfo.pfnUserCallback = VulkanUtils::debugCallback;
}

/*
    Настраивает debug messenger для получения сообщений от validation layers
    
    Этот метод выполняет следующие действия:
    1. Проверяет, включены ли validation layers (если нет - выходит)
    2. Заполняет структуру настроек debug messenger через populateDebugMessengerCreateInfo()
    3. Создает debug messenger с помощью расширения VK_EXT_debug_utils
    4. Сохраняет handle debug messenger в переменной debugMessenger для последующего удаления
    
    Debug messenger будет получать все сообщения от validation layers и передавать их
    в нашу callback функцию для вывода в консоль
*/
void VulkanCubeApplication::setupDebugMessenger() {
    // Если validation layers отключены, debug messenger не нужен
    if (!enableValidationLayers) return;

    // Заполняем структуру настроек debug messenger
    VkDebugUtilsMessengerCreateInfoEXT createInfo;
    populateDebugMessengerCreateInfo(createInfo);

    // Создаем debug messenger с помощью расширения VK_EXT_debug_utils
    // Используем wrapper функцию, так как это расширение может быть недоступно
    if (VulkanUtils::CreateDebugUtilsMessengerEXT(instance, &createInfo, nullptr, &debugMessenger) != VK_SUCCESS) {
        throw std::runtime_error("failed to set up debug messenger!");
    }
}

/*
    Создает поверхность для отрисовки, связывающую Vulkan с окном GLFW
    
    Этот метод выполняет следующие действия:
    1. Использует GLFW для создания VkSurfaceKHR, который является абстракцией
       над нативной поверхностью окна операционной системы
    2. Surface необходим для создания swap chain и представления изображений на экране
    3. GLFW автоматически выбирает правильное расширение поверхности в зависимости от ОС:
       - Windows: VK_KHR_win32_surface
       - Linux: VK_KHR_xlib_surface или VK_KHR_xcb_surface
       - macOS: VK_KHR_metal_surface
    4. Сохраняет handle поверхности в переменной surface для дальнейшего использования
*/
void VulkanCubeApplication::createSurface() {
    // GLFW создает поверхность, совместимую с текущей операционной системой
    if (glfwCreateWindowSurface(instance, window, nullptr, &surface) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface!");
    }
}

/*
    Выбирает подходящую видеокарту из доступных физических устройств
    
    Этот метод выполняет следующие шаги:
    1. Получает количество доступных физических устройств с поддержкой Vulkan
    2. Проверяет, что хотя бы одно устройство найдено
    3. Получает список всех физических устройств
    4. Проходит по каждому устройству и проверяет его пригодность через isDeviceSuitable():
       - Наличие нужных семейств очередей (графика и презентация)
       - Поддержка необходимых расширений (swap chain)
       - Адекватная поддержка swap chain (форматы и режимы презентации)
       - Поддержка анизотропной фильтрации
    5. Выбирает первое подходящее устройство и сохраняет в physicalDevice
    6. Если ни одно устройство не подходит - выбрасывает исключение
*/
void VulkanCubeApplication::pickPhysicalDevice() {
    // Получаем количество доступных физических устройств
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

    // Проверяем, что есть хотя бы одно устройство с поддержкой Vulkan
    if (deviceCount == 0) {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }

    // Получаем список всех физических устройств
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    // Проходим по всем устройствам и ищем подходящее
    for (const auto& device : devices) {
        if (isDeviceSuitable(device)) {
            physicalDevice = device;  // Сохраняем первое подходящее устройство
            break;
        }
    }

    // Проверяем, что подходящее устройство найдено
    if (physicalDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("failed to find a suitable GPU!");
    }
}

/*
    Создает логическое устройство и получает очереди для команд
    
    Этот метод выполняет следующие шаги:
    1. Находит индексы семейств очередей для выбранного физического устройства
    2. Создает структуры для запроса очередей:
       - Использует set для исключения дубликатов (графика и презентация могут быть в одном семействе)
       - Устанавливает приоритет очередей (1.0f - максимальный)
       - Запрашивает по одной очереди из каждого уникального семейства
    3. Настраивает необходимые возможности устройства:
       - Включает анизотропную фильтрацию для качественного отображения текстур
    4. Заполняет структуру создания логического устройства:
       - Указывает запрашиваемые очереди
       - Включает необходимые расширения (VK_KHR_swapchain)
       - Добавляет validation layers для debug режима
    5. Создает логическое устройство
    6. Получает handle'ы созданных очередей для дальнейшего использования
*/
void VulkanCubeApplication::createLogicalDevice() {
    // Находим индексы семейств очередей
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);

    // Создаем список структур для создания очередей
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    // Используем set для исключения дубликатов (графика и презентация могут быть в одном семействе)
    std::set<uint32_t> uniqueQueueFamilies = {indices.graphicsFamily.value(), indices.presentFamily.value()};

    // Устанавливаем максимальный приоритет для всех очередей
    float queuePriority = 1.0f;
    for (uint32_t queueFamily : uniqueQueueFamilies) {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = queueFamily;
        queueCreateInfo.queueCount = 1;                    // Запрашиваем одну очередь
        queueCreateInfo.pQueuePriorities = &queuePriority; // Максимальный приоритет
        queueCreateInfos.push_back(queueCreateInfo);
    }

    // Настраиваем необходимые возможности устройства
    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures.samplerAnisotropy = VK_TRUE;  // Включаем анизотропную фильтрацию

    // Заполняем основную структуру создания устройства
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();
    createInfo.pEnabledFeatures = &deviceFeatures;
    
    // Включаем необходимые расширения устройства
    createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    // Добавляем validation layers для debug режима
    if (enableValidationLayers) {
        createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
        createInfo.ppEnabledLayerNames = validationLayers.data();
    } else {
        createInfo.enabledLayerCount = 0;
    }

    // Создаем логическое устройство
    if (vkCreateDevice(physicalDevice, &createInfo, nullptr, &device) != VK_SUCCESS) {
        throw std::runtime_error("failed to create logical device!");
    }

    // Получаем handle'ы созданных очередей
    vkGetDeviceQueue(device, indices.graphicsFamily.value(), 0, &graphicsQueue);  // Очередь для графических команд
    vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue);    // Очередь для презентации
}

/*
    создает цепочку буферов для плавной смены кадров с учетом возможностей устройства
*/
void VulkanCubeApplication::createSwapChain() {
    SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physicalDevice);

    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
    VkPresentModeKHR presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);
    VkExtent2D extent = chooseSwapExtent(swapChainSupport.capabilities);

    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
    if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);
    uint32_t queueFamilyIndices[] = {indices.graphicsFamily.value(), indices.presentFamily.value()};

    if (indices.graphicsFamily != indices.presentFamily) {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    createInfo.preTransform = swapChainSupport.capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    if (vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapChain) != VK_SUCCESS) {
        throw std::runtime_error("failed to create swap chain!");
    }

    vkGetSwapchainImagesKHR(device, swapChain, &imageCount, nullptr);
    swapChainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapChain, &imageCount, swapChainImages.data());

    swapChainImageFormat = surfaceFormat.format;
    swapChainExtent = extent;
}

/*
    создает представления изображений для всех изображений в swap chain
*/
void VulkanCubeApplication::createImageViews() {
    swapChainImageViews.resize(swapChainImages.size());

    for (size_t i = 0; i < swapChainImages.size(); i++) {
        swapChainImageViews[i] = createImageView(swapChainImages[i], swapChainImageFormat, VK_IMAGE_ASPECT_COLOR_BIT);
    }
}
