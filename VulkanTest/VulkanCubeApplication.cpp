#include "VulkanCubeApplication.h"
#include "CubeGeometry.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <set>

void VulkanCubeApplication::run() {
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

// Инициализация окна с обработкой событий клавиатуры
void VulkanCubeApplication::initWindow() {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan Cubes with Orbital Camera", nullptr, nullptr);
    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetScrollCallback(window, scrollCallback); // Добавляем callback для колеса мыши (зум)
}

// Callback для изменения размера окна
void VulkanCubeApplication::framebufferResizeCallback(GLFWwindow* window, int width, int height) {
    auto app = reinterpret_cast<VulkanCubeApplication*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;
}

// Callback для обработки клавиш (переключение режимов)
void VulkanCubeApplication::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    auto app = reinterpret_cast<VulkanCubeApplication*>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS) {
        app->renderMode = (app->renderMode + 1) % 3;
        std::cout << "Switched to render mode: " << app->renderMode << std::endl;
    }
}

// Инициализация Vulkan следуя структуре туториала
void VulkanCubeApplication::initVulkan() {
    createInstance();           // Создание instance
    setupDebugMessenger();     // Настройка validation layers
    createSurface();           // Создание surface для отрисовки
    pickPhysicalDevice();      // Выбор физического устройства
    createLogicalDevice();     // Создание логического устройства
    createSwapChain();         // Создание swap chain
    createImageViews();        // Создание image views
    createRenderPass();        // Создание render pass
    createShadowRenderPass();  // Создание shadow render pass
    createDescriptorSetLayout(); // Создание layout для descriptors
    createGraphicsPipeline();  // Создание graphics pipeline
    createShadowPipeline();    // Создание shadow pipeline
    createCommandPool();       // Создание command pool
    createDepthResources();    // Создание depth buffer
    createShadowResources();   // Создание shadow map для теней
    createFramebuffers();      // Создание framebuffers
        createTextureImages();     // Загрузка текстур
        createTextureImageViews(); // Создание image view для текстур
    createTextureSampler();    // Создание sampler для текстур
    createVertexBuffer();      // Создание vertex buffer куба
    createIndexBuffer();       // Создание index buffer куба
    createPlaneVertexBuffer(); // Создание vertex buffer плоскости
    createPlaneIndexBuffer();  // Создание index buffer плоскости
    createUniformBuffers();    // Создание uniform buffers
    createDescriptorPool();    // Создание descriptor pool
    createDescriptorSets();    // Создание descriptor sets
    createCommandBuffers();    // Создание command buffers
    createSyncObjects();       // Создание объектов синхронизации
}

// Главный цикл отрисовки
void VulkanCubeApplication::mainLoop() {
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        drawFrame();
    }
    vkDeviceWaitIdle(device);
}

// Очистка ресурсов в правильном порядке
void VulkanCubeApplication::cleanup() {
    cleanupSwapChain();

    vkDestroySampler(device, textureSampler, nullptr);
    
    // Очистка shadow resources
    vkDestroyFramebuffer(device, shadowFramebuffer, nullptr);
    vkDestroySampler(device, shadowSampler, nullptr);
    vkDestroyImageView(device, shadowImageView, nullptr);
    vkDestroyImage(device, shadowImage, nullptr);
    vkFreeMemory(device, shadowImageMemory, nullptr);
    vkDestroyPipeline(device, shadowPipeline, nullptr);
    vkDestroyPipelineLayout(device, shadowPipelineLayout, nullptr);
    vkDestroyRenderPass(device, shadowRenderPass, nullptr);
    
    // Очистка первой текстуры
    vkDestroyImageView(device, textureImageView1, nullptr);
    vkDestroyImage(device, textureImage1, nullptr);
    vkFreeMemory(device, textureImageMemory1, nullptr);
    
    // Очистка второй текстуры
    vkDestroyImageView(device, textureImageView2, nullptr);
    vkDestroyImage(device, textureImage2, nullptr);
    vkFreeMemory(device, textureImageMemory2, nullptr);

    // Очистка uniform buffers
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkDestroyBuffer(device, uniformBuffers[i], nullptr);
        vkFreeMemory(device, uniformBuffersMemory[i], nullptr);
    }

    vkDestroyDescriptorPool(device, descriptorPool, nullptr);
    vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);

    vkDestroyBuffer(device, indexBuffer, nullptr);
    vkFreeMemory(device, indexBufferMemory, nullptr);
    vkDestroyBuffer(device, vertexBuffer, nullptr);
    vkFreeMemory(device, vertexBufferMemory, nullptr);
    
    // Очистка буферов плоскости
    vkDestroyBuffer(device, planeIndexBuffer, nullptr);
    vkFreeMemory(device, planeIndexBufferMemory, nullptr);
    vkDestroyBuffer(device, planeVertexBuffer, nullptr);
    vkFreeMemory(device, planeVertexBufferMemory, nullptr);

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkDestroySemaphore(device, renderFinishedSemaphores[i], nullptr);
        vkDestroySemaphore(device, imageAvailableSemaphores[i], nullptr);
        vkDestroyFence(device, inFlightFences[i], nullptr);
    }

    vkDestroyCommandPool(device, commandPool, nullptr);
    vkDestroyDevice(device, nullptr);

    if (enableValidationLayers) {
        VulkanUtils::DestroyDebugUtilsMessengerEXT(instance, debugMessenger, nullptr);
    }

    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);

    glfwDestroyWindow(window);
    glfwTerminate();
}

// Callback для обработки движения мыши
void VulkanCubeApplication::mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    auto app = reinterpret_cast<VulkanCubeApplication*>(glfwGetWindowUserPointer(window));
    
    // Обрабатываем движение только если зажата левая кнопка мыши
    if (!app->leftMousePressed) {
        app->firstMouse = true; // Сбрасываем флаг при отпускании кнопки
        return;
    }
    
    if (app->firstMouse) {
        app->lastX = static_cast<float>(xpos);
        app->lastY = static_cast<float>(ypos);
        app->firstMouse = false;
    }
    
    float xoffset = static_cast<float>(xpos - app->lastX);
    float yoffset = static_cast<float>(app->lastY - ypos); // Инвертируем Y, так как координаты экрана идут сверху вниз
    app->lastX = static_cast<float>(xpos);
    app->lastY = static_cast<float>(ypos);
    
    app->processMouseMovement(xoffset, yoffset);
}

// Обработка движения мыши для орбитального вращения камеры
void VulkanCubeApplication::processMouseMovement(float xoffset, float yoffset) {
    float sensitivity = 0.3f;  // Чувствительность вращения
    xoffset *= sensitivity;
    yoffset *= sensitivity;
    
    // Обновляем углы в сферических координатах
    cameraTheta -= xoffset;  // Горизонтальное вращение (азимут)
    cameraPhi += yoffset;    // Вертикальное вращение (возвышение)
    
    // Ограничиваем вертикальный угол, чтобы не переворачивать камеру
    if (cameraPhi < minPhi)
        cameraPhi = minPhi;
    if (cameraPhi > maxPhi)
        cameraPhi = maxPhi;
    
    updateCameraPosition();
}

// Обработка прокрутки колеса мыши для зума
void VulkanCubeApplication::processMouseScroll(float yoffset) {
    cameraRadius -= yoffset * 0.5f;  // Изменяем расстояние до центра
    
    // Ограничиваем зум
    if (cameraRadius < minRadius)
        cameraRadius = minRadius;
    if (cameraRadius > maxRadius)
        cameraRadius = maxRadius;
    
    updateCameraPosition();
}

// Пересчет позиции камеры из сферических координат
void VulkanCubeApplication::updateCameraPosition() {
    // Конвертируем сферические координаты в декартовы
    // x = r * sin(phi) * cos(theta)
    // y = r * cos(phi)
    // z = r * sin(phi) * sin(theta)
    
    float thetaRad = glm::radians(cameraTheta);
    float phiRad = glm::radians(cameraPhi);
    
    cameraPos.x = cameraTarget.x + cameraRadius * sin(phiRad) * cos(thetaRad);
    cameraPos.y = cameraTarget.y + cameraRadius * cos(phiRad);
    cameraPos.z = cameraTarget.z + cameraRadius * sin(phiRad) * sin(thetaRad);
}

// Callback для обработки кнопок мыши
void VulkanCubeApplication::mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    auto app = reinterpret_cast<VulkanCubeApplication*>(glfwGetWindowUserPointer(window));
    
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            app->leftMousePressed = true;
            app->firstMouse = true; // Сбрасываем флаг при нажатии для плавного начала
        } else if (action == GLFW_RELEASE) {
            app->leftMousePressed = false;
        }
    }
}

// Callback для обработки колеса мыши (зум)
void VulkanCubeApplication::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    auto app = reinterpret_cast<VulkanCubeApplication*>(glfwGetWindowUserPointer(window));
    app->processMouseScroll(static_cast<float>(yoffset));
}
