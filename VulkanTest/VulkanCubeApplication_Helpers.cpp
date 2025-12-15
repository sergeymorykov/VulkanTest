#include "VulkanCubeApplication.h"
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <algorithm>
#include <limits>
#include <set>

/*
    Проверяет доступность слоев валидации на системе
    
    Этот метод выполняет следующие действия:
    1. Получает количество доступных слоев валидации в системе
    2. Запрашивает список всех доступных слоев с их свойствами
    3. Проходит по каждому требуемому слою из validationLayers
    4. Для каждого требуемого слоя ищет соответствие среди доступных:
       - Сравнивает имена слоев с помощью strcmp()
       - Если слой найден - переходит к следующему требуемому слою
       - Если хотя бы один слой не найден - возвращает false
    5. Если все требуемые слои найдены - возвращает true
    
    Используется для проверки перед созданием Vulkan instance в debug режиме
*/
bool VulkanCubeApplication::checkValidationLayerSupport() {
    // Получаем количество доступных слоев валидации
    uint32_t layerCount;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    // Получаем список всех доступных слоев
    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    // Проверяем каждый требуемый слой
    for (const char* layerName : validationLayers) {
        bool layerFound = false;

        // Ищем текущий требуемый слой среди доступных
        for (const auto& layerProperties : availableLayers) {
            if (strcmp(layerName, layerProperties.layerName) == 0) {
                layerFound = true;
                break;
            }
        }

        // Если хотя бы один слой не найден - валидация недоступна
        if (!layerFound) {
            return false;
        }
    }

    // Все требуемые слои найдены
    return true;
}

/*
    Возвращает список необходимых расширений для Vulkan instance
    
    Этот метод выполняет следующие действия:
    1. Запрашивает у GLFW список расширений, необходимых для работы с окнами:
       - На Windows: VK_KHR_surface, VK_KHR_win32_surface
       - На Linux: VK_KHR_surface, VK_KHR_xlib_surface (или xcb)
       - На macOS: VK_KHR_surface, VK_KHR_metal_surface
    2. Создает вектор расширений на основе требований GLFW
    3. Если включены validation layers, добавляет VK_EXT_debug_utils:
       - Это расширение необходимо для работы debug messenger
       - Позволяет получать отладочные сообщения от validation layers
    4. Возвращает полный список расширений для создания instance
    
    Расширения критически важны - без них Vulkan не сможет работать с окнами
*/
std::vector<const char*> VulkanCubeApplication::getRequiredExtensions() {
    // Получаем расширения, необходимые GLFW для работы с окнами
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions;
    glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // Создаем вектор расширений на основе требований GLFW
    std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

    // Добавляем расширение для debug utils если включены validation layers
    if (enableValidationLayers) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    return extensions;
}

/*
    Проверяет подходит ли физическое устройство для наших нужд
    
    Этот метод выполняет комплексную проверку устройства по четырем критериям:
    
    1. Семейства очередей:
       - Ищет семейство очередей с поддержкой графических команд (VK_QUEUE_GRAPHICS_BIT)
       - Ищет семейство очередей с поддержкой презентации на нашу поверхность
       - Проверяет что оба семейства найдены (могут совпадать)
    
    2. Поддержка расширений устройства:
       - Проверяет наличие VK_KHR_swapchain (критически важно для отрисовки в окно)
       - Без этого расширения невозможно создать swap chain
    
    3. Адекватность поддержки swap chain:
       - Проверяет что устройство поддерживает хотя бы один формат поверхности
       - Проверяет что устройство поддерживает хотя бы один режим презентации
       - Без этого swap chain будет неработоспособен
    
    4. Поддержка анизотропной фильтрации:
       - Необходима для качественного отображения текстур под углом
       - Значительно улучшает визуальное качество
    
    Возвращает true только если все критерии выполнены
*/
bool VulkanCubeApplication::isDeviceSuitable(VkPhysicalDevice device) {
    // Проверяем наличие необходимых семейств очередей
    QueueFamilyIndices indices = findQueueFamilies(device);

    // Проверяем поддержку необходимых расширений устройства
    bool extensionsSupported = checkDeviceExtensionSupport(device);

    // Проверяем адекватность поддержки swap chain (только если расширения поддерживаются)
    bool swapChainAdequate = false;
    if (extensionsSupported) {
        SwapChainSupportDetails swapChainSupport = querySwapChainSupport(device);
        // Swap chain считается адекватным если есть хотя бы один формат и один режим презентации
        swapChainAdequate = !swapChainSupport.formats.empty() && !swapChainSupport.presentModes.empty();
    }

    // Проверяем поддержку необходимых возможностей устройства
    VkPhysicalDeviceFeatures supportedFeatures;
    vkGetPhysicalDeviceFeatures(device, &supportedFeatures);

    // Устройство подходит только если все критерии выполнены
    return indices.isComplete() &&           // Есть нужные семейства очередей
           extensionsSupported &&            // Поддерживает необходимые расширения
           swapChainAdequate &&             // Swap chain работоспособен
           supportedFeatures.samplerAnisotropy;  // Поддерживает анизотропную фильтрацию
}

/*
    проверяет поддержку необходимых расширений устройством
*/
bool VulkanCubeApplication::checkDeviceExtensionSupport(VkPhysicalDevice device) {
    uint32_t extensionCount;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

    std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

    for (const auto& extension : availableExtensions) {
        requiredExtensions.erase(extension.extensionName);
    }

    return requiredExtensions.empty();
}

/*
    Находит индексы семейств очередей (графика и презентация) для устройства
    
    Этот метод выполняет поиск подходящих семейств очередей:
    
    1. Получает количество и список всех семейств очередей устройства
    2. Проходит по каждому семейству и проверяет его возможности:
    
       Для графического семейства:
       - Проверяет флаг VK_QUEUE_GRAPHICS_BIT в queueFlags
       - Это семейство может выполнять команды рисования (draw calls)
       - Сохраняет индекс в indices.graphicsFamily
    
       Для семейства презентации:
       - Вызывает vkGetPhysicalDeviceSurfaceSupportKHR() для проверки
       - Проверяет может ли семейство выводить изображения на нашу поверхность
       - Сохраняет индекс в indices.presentFamily
    
    3. Оптимизация: прерывает поиск когда оба семейства найдены
    4. Возвращает структуру с индексами (могут совпадать для одного семейства)
    
    Примечание: На многих устройствах графика и презентация находятся в одном семействе
*/
QueueFamilyIndices VulkanCubeApplication::findQueueFamilies(VkPhysicalDevice device) {
    QueueFamilyIndices indices;

    // Получаем количество семейств очередей
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    // Получаем свойства всех семейств очередей
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

    // Проходим по всем семействам и ищем подходящие
    int i = 0;
    for (const auto& queueFamily : queueFamilies) {
        // Проверяем поддержку графических команд
        if (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            indices.graphicsFamily = i;
        }

        // Проверяем поддержку презентации на нашу поверхность
        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

        if (presentSupport) {
            indices.presentFamily = i;
        }

        // Оптимизация: если оба семейства найдены, можно прекратить поиск
        if (indices.isComplete()) {
            break;
        }

        i++;
    }

    return indices;
}

/*
    получает детали поддержки swap chain устройством (форматы, режимы презентации)
*/
SwapChainSupportDetails VulkanCubeApplication::querySwapChainSupport(VkPhysicalDevice device) {
    SwapChainSupportDetails details;

    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities);

    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);

    if (formatCount != 0) {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats.data());
    }

    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);

    if (presentModeCount != 0) {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes.data());
    }

    return details;
}

/*
    выбирает оптимальный формат поверхности из доступных (предпочитает SRGB)
*/
VkSurfaceFormatKHR VulkanCubeApplication::chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats) {
    for (const auto& availableFormat : availableFormats) {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return availableFormat;
        }
    }

    return availableFormats[0];
}

/*
    выбирает режим презентации (предпочитает тройную буферизацию, иначе V-Sync)
*/
VkPresentModeKHR VulkanCubeApplication::chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes) {
    for (const auto& availablePresentMode : availablePresentModes) {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
            return availablePresentMode;
        }
    }

    return VK_PRESENT_MODE_FIFO_KHR;
}

/*
    выбирает разрешение swap chain в зависимости от возможностей окна
*/
VkExtent2D VulkanCubeApplication::chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities) {
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        return capabilities.currentExtent;
    } else {
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);

        VkExtent2D actualExtent = {
            static_cast<uint32_t>(width),
            static_cast<uint32_t>(height)
        };

        actualExtent.width = std::clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        actualExtent.height = std::clamp(actualExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

        return actualExtent;
    }
}

/*
    создает модуль шейдера из скомпилированного SPIR-V кода
*/
VkShaderModule VulkanCubeApplication::createShaderModule(const std::vector<char>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule shaderModule;
    if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module!");
    }

    return shaderModule;
}

/*
    находит подходящий формат для буфера глубины
*/
VkFormat VulkanCubeApplication::findDepthFormat() {
    return findSupportedFormat(
        {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT},
        VK_IMAGE_TILING_OPTIMAL,
        VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT
    );
}

/*
    находит поддерживаемый формат из списка кандидатов с нужными свойствами
*/
VkFormat VulkanCubeApplication::findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags features) {
    for (VkFormat format : candidates) {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(physicalDevice, format, &props);

        if (tiling == VK_IMAGE_TILING_LINEAR && (props.linearTilingFeatures & features) == features) {
            return format;
        } else if (tiling == VK_IMAGE_TILING_OPTIMAL && (props.optimalTilingFeatures & features) == features) {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported format!");
}

/*
    проверяет содержит ли формат компонент stencil (для буфера глубины)
*/
bool VulkanCubeApplication::hasStencilComponent(VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
}

/*
    находит подходящий тип памяти GPU для буфера или изображения
*/
uint32_t VulkanCubeApplication::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}
