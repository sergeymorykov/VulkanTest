#include "VulkanCubeApplication.h"
#include "CubeGeometry.h"
#include "PlaneGeometry.h"
#include <stdexcept>
#include <chrono>
#include <array>

/*
    Создает render pass - описывает процесс рендеринга и используемые буферы
    
    Render pass определяет структуру кадра и описывает:
    1. Какие attachment'ы (буферы) будут использоваться
    2. Как эти буферы должны загружаться и сохраняться
    3. Как организованы subpass'ы и их зависимости
    
    В нашем случае создается простой render pass с двумя attachment'ами:
    - Color attachment (цветовой буфер)
    - Depth attachment (буфер глубины)
    
    Этапы создания:
    1. Настройка color attachment - для хранения цветов пикселей
    2. Настройка depth attachment - для корректного отображения глубины
    3. Создание ссылок на attachment'ы для использования в subpass
    4. Описание единственного subpass'а для графического pipeline
    5. Настройка зависимостей между subpass'ами для синхронизации
    6. Создание финального render pass объекта
*/
void VulkanCubeApplication::createRenderPass() {
    // Настройка цветового attachment'а
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapChainImageFormat;              // Формат совпадает с swap chain
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;            // Без мультисэмплинга
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;       // Очищать в начале кадра
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;     // Сохранять результат после рендеринга
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // Stencil не используется
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;   // Не важно какой layout в начале
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; // Готов для презентации

    // Настройка depth attachment'а
    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = findDepthFormat();                 // Автоматически выбранный формат глубины
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;            // Без мультисэмплинга
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;       // Очищать буфер глубины
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; // Не нужно сохранять после рендеринга
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // Stencil не используется
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;   // Не важно какой layout в начале
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL; // Оптимальный для depth testing

    // Создание ссылок на attachment'ы для использования в subpass
    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;                          // Индекс в массиве attachments
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // Оптимальный layout для записи цвета

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 1;                          // Индекс в массиве attachments
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL; // Оптимальный для depth testing

    // Описание единственного subpass'а
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; // Графический pipeline
    subpass.colorAttachmentCount = 1;                           // Один цветовой attachment
    subpass.pColorAttachments = &colorAttachmentRef;            // Ссылка на цветовой attachment
    subpass.pDepthStencilAttachment = &depthAttachmentRef;      // Ссылка на depth attachment

    // Настройка зависимостей между subpass'ами для правильной синхронизации
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;               // Внешние операции (до render pass)
    dependency.dstSubpass = 0;                                 // Наш subpass (индекс 0)
    // Ждем завершения операций с цветом и depth testing
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = 0;                              // Не ждем конкретных операций доступа
    // Блокируем операции записи в цвет и depth до готовности
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    // Создание финального render pass объекта
    std::array<VkAttachmentDescription, 2> attachments = {colorAttachment, depthAttachment};
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create render pass!");
    }
}

/*
    Создает layout для descriptor sets - описывает ресурсы доступные шейдерам
    
    Descriptor set layout определяет какие ресурсы (буферы, текстуры, сэмплеры) 
    будут доступны шейдерам и как они организованы.
    
    В нашем приложении используются два типа ресурсов:
    
    1. Uniform Buffer Object (binding = 0):
       - Содержит матрицы трансформации (model, view, projection)
       - Параметры освещения (позиция света, камеры)
       - Режим отрисовки (цвета/текстуры)
       - Доступен как в vertex, так и в fragment шейдере
    
    2. Combined Image Sampler (binding = 1):
       - Комбинация текстуры и сэмплера для фильтрации
       - Используется только в fragment шейдере для наложения текстур
       - Позволяет переключаться между разными текстурами
    
    Этот layout будет использоваться при создании descriptor sets и pipeline layout
*/
void VulkanCubeApplication::createDescriptorSetLayout() {
    // Настройка binding'а для Uniform Buffer Object
    VkDescriptorSetLayoutBinding uboLayoutBinding{};
    uboLayoutBinding.binding = 0;                               // Соответствует layout(binding = 0) в шейдере
    uboLayoutBinding.descriptorCount = 1;                       // Один uniform buffer
    uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; // Тип: uniform buffer
    uboLayoutBinding.pImmutableSamplers = nullptr;             // Immutable samplers не используются
    // Доступен в vertex шейдере (для матриц) и fragment шейдере (для освещения)
    uboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    // Настройка binding'а для текстуры с сэмплером
    VkDescriptorSetLayoutBinding samplerLayoutBinding{};
    samplerLayoutBinding.binding = 1;                           // Соответствует layout(binding = 1) в шейдере
    samplerLayoutBinding.descriptorCount = 1;                   // Одна текстура
    samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; // Текстура + сэмплер
    samplerLayoutBinding.pImmutableSamplers = nullptr;         // Сэмплер будет задан отдельно
    samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; // Используется только в fragment шейдере

    // Настройка binding'а для shadow map (карты теней)
    VkDescriptorSetLayoutBinding shadowSamplerLayoutBinding{};
    shadowSamplerLayoutBinding.binding = 2;                     // Соответствует layout(binding = 2) в шейдере
    shadowSamplerLayoutBinding.descriptorCount = 1;             // Одна shadow map
    shadowSamplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; // Depth texture + сэмплер
    shadowSamplerLayoutBinding.pImmutableSamplers = nullptr;
    shadowSamplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; // Используется для проверки теней

    // Создание descriptor set layout из всех binding'ов
    std::array<VkDescriptorSetLayoutBinding, 3> bindings = {uboLayoutBinding, samplerLayoutBinding, shadowSamplerLayoutBinding};
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor set layout!");
    }
}

/*
    Создает графический pipeline - полное описание процесса рендеринга
    
    Graphics pipeline в Vulkan описывает весь процесс преобразования вершин в пиксели.
    Это самая сложная часть настройки Vulkan, включающая множество этапов:
    
    Основные этапы создания pipeline:
    1. Загрузка и настройка шейдеров (vertex и fragment)
    2. Описание формата входных вершин
    3. Настройка сборки примитивов (треугольники)
    4. Конфигурация viewport и scissor (динамические)
    5. Настройка растеризации (заполнение треугольников)
    6. Конфигурация мультисэмплинга (сглаживания)
    7. Настройка depth/stencil testing
    8. Конфигурация смешивания цветов
    9. Создание pipeline layout (ресурсы для шейдеров)
    10. Сборка финального pipeline объекта
    
    Pipeline является immutable - после создания его нельзя изменить.
    Для изменения настроек нужно создавать новый pipeline.
*/
void VulkanCubeApplication::createGraphicsPipeline() {
    // 1. Загрузка скомпилированных шейдеров из файлов
    auto vertShaderCode = VulkanUtils::readFile("shaders/vert.spv");  // Vertex шейдер (SPIR-V)
    auto fragShaderCode = VulkanUtils::readFile("shaders/frag.spv");  // Fragment шейдер (SPIR-V)

    // Создание shader modules из байт-кода
    VkShaderModule vertShaderModule = createShaderModule(vertShaderCode);
    VkShaderModule fragShaderModule = createShaderModule(fragShaderCode);

    // Настройка vertex shader stage
    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;     // Тип: vertex shader
    vertShaderStageInfo.module = vertShaderModule;              // Загруженный модуль
    vertShaderStageInfo.pName = "main";                         // Точка входа в шейдер

    // Настройка fragment shader stage
    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;   // Тип: fragment shader
    fragShaderStageInfo.module = fragShaderModule;              // Загруженный модуль
    fragShaderStageInfo.pName = "main";                         // Точка входа в шейдер

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    // 2. Настройка формата входных вершин
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    // Получаем описание формата вершин из класса Vertex
    auto bindingDescription = Vertex::getBindingDescription();      // Как читать вершины из буфера
    auto attributeDescriptions = Vertex::getAttributeDescriptions(); // Атрибуты: позиция, цвет, UV

    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

    // 3. Настройка сборки примитивов
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;   // Рисуем треугольники
    inputAssembly.primitiveRestartEnable = VK_FALSE;               // Не используем restart index

    // 4. Настройка viewport и scissor (будут динамическими)
    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;    // Один viewport
    viewportState.scissorCount = 1;     // Один scissor rectangle

    // 5. Настройка растеризации
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;                     // Не обрезать по глубине
    rasterizer.rasterizerDiscardEnable = VK_FALSE;              // Не отбрасывать примитивы
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;              // Заполнять треугольники
    rasterizer.lineWidth = 1.0f;                                // Толщина линий
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;                // Отбрасывать задние грани
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;     // Передние грани против часовой стрелки
    rasterizer.depthBiasEnable = VK_FALSE;                      // Не использовать depth bias

    // 6. Настройка мультисэмплинга (сглаживания)
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;               // Отключаем мультисэмплинг
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT; // Один сэмпл на пиксель

    // 7. Настройка depth и stencil testing
    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;                     // Включаем depth test
    depthStencil.depthWriteEnable = VK_TRUE;                    // Записываем в depth buffer
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;          // Ближние объекты перекрывают дальние
    depthStencil.depthBoundsTestEnable = VK_FALSE;              // Не используем depth bounds
    depthStencil.stencilTestEnable = VK_FALSE;                  // Не используем stencil test

    // 8. Настройка смешивания цветов для одного attachment'а
    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | 
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT; // Записываем все каналы
    colorBlendAttachment.blendEnable = VK_FALSE;                // Отключаем alpha blending

    // Глобальные настройки смешивания
    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;                     // Не используем логические операции
    colorBlending.logicOp = VK_LOGIC_OP_COPY;                   // Просто копируем цвет
    colorBlending.attachmentCount = 1;                          // Один color attachment
    colorBlending.pAttachments = &colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f;                     // Константы смешивания (не используются)
    colorBlending.blendConstants[1] = 0.0f;
    colorBlending.blendConstants[2] = 0.0f;
    colorBlending.blendConstants[3] = 0.0f;

    // Настройка динамических состояний (могут изменяться без пересоздания pipeline)
    std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,  // Viewport может изменяться (при ресайзе окна)
        VK_DYNAMIC_STATE_SCISSOR    // Scissor rectangle может изменяться
    };
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    // 9. Создание pipeline layout (описывает ресурсы доступные шейдерам)
    // Настройка push constants для модельной матрицы
    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;  // Используется в vertex shader
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(PushConstants);             // Размер структуры PushConstants
    
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;                      // Один descriptor set layout
    pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;      // Layout созданный ранее
    pipelineLayoutInfo.pushConstantRangeCount = 1;              // Используем push constants
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create pipeline layout!");
    }

    // 10. Сборка финального graphics pipeline
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;                                // Vertex + Fragment шейдеры
    pipelineInfo.pStages = shaderStages;                        // Массив shader stages
    pipelineInfo.pVertexInputState = &vertexInputInfo;          // Формат вершин
    pipelineInfo.pInputAssemblyState = &inputAssembly;          // Сборка примитивов
    pipelineInfo.pViewportState = &viewportState;               // Viewport/scissor
    pipelineInfo.pRasterizationState = &rasterizer;             // Растеризация
    pipelineInfo.pMultisampleState = &multisampling;            // Мультисэмплинг
    pipelineInfo.pDepthStencilState = &depthStencil;            // Depth/stencil
    pipelineInfo.pColorBlendState = &colorBlending;             // Смешивание цветов
    pipelineInfo.pDynamicState = &dynamicState;                 // Динамические состояния
    pipelineInfo.layout = pipelineLayout;                       // Pipeline layout
    pipelineInfo.renderPass = renderPass;                       // Совместимый render pass
    pipelineInfo.subpass = 0;                                   // Индекс subpass'а
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;           // Базовый pipeline (не используется)

    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline) != VK_SUCCESS) {
        throw std::runtime_error("failed to create graphics pipeline!");
    }

    // Очищаем временные shader modules (они больше не нужны)
    vkDestroyShaderModule(device, fragShaderModule, nullptr);
    vkDestroyShaderModule(device, vertShaderModule, nullptr);
}

/*
    Записывает команды рисования в командный буфер для конкретного кадра
    
    Командный буфер содержит последовательность команд для GPU, которые будут
    выполнены для отрисовки одного кадра. Этот метод записывает все необходимые
    команды в правильном порядке:
    
    Последовательность команд:
    1. Начало записи командного буфера
    2. Начало render pass с очисткой буферов
    3. Привязка graphics pipeline
    4. Установка динамических состояний (viewport, scissor)
    5. Привязка vertex и index буферов
    6. Привязка descriptor sets (ресурсы для шейдеров)
    7. Команда рисования с индексами
    8. Завершение render pass и командного буфера
    
    Каждый кадр использует свой командный буфер для параллельной работы GPU/CPU
*/
void VulkanCubeApplication::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    // Начинаем запись командного буфера
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    // Получаем время для анимации
    static auto startTime = std::chrono::high_resolution_clock::now();
    auto currentTime = std::chrono::high_resolution_clock::now();
    float time = std::chrono::duration<float, std::chrono::seconds::period>(currentTime - startTime).count();
    
    // Подготавливаем модельные матрицы для всех объектов
    PushConstants pushConstants1{};
    pushConstants1.model = glm::translate(glm::mat4(1.0f), glm::vec3(-1.2f, 0.5f, 0.0f));
    pushConstants1.model = glm::rotate(pushConstants1.model, time * glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    
    PushConstants pushConstants2{};
    pushConstants2.model = glm::translate(glm::mat4(1.0f), glm::vec3(1.2f, -0.5f, -1.0f));
    pushConstants2.model = glm::rotate(pushConstants2.model, time * glm::radians(45.0f), glm::vec3(1.0f, 1.0f, 0.0f));
    
    PushConstants pushConstantsPlane{};
    pushConstantsPlane.model = glm::mat4(1.0f);

    // ============== SHADOW PASS ==============
    // Рендерим сцену с точки зрения источника света в shadow map
    {
        VkRenderPassBeginInfo shadowPassInfo{};
        shadowPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        shadowPassInfo.renderPass = shadowRenderPass;
        shadowPassInfo.framebuffer = shadowFramebuffer;
        shadowPassInfo.renderArea.offset = {0, 0};
        shadowPassInfo.renderArea.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE};
        
        VkClearValue clearValue{};
        clearValue.depthStencil = {1.0f, 0};
        shadowPassInfo.clearValueCount = 1;
        shadowPassInfo.pClearValues = &clearValue;
        
        vkCmdBeginRenderPass(commandBuffer, &shadowPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipeline);
        
        // Устанавливаем viewport и scissor для shadow map
        VkViewport shadowViewport{};
        shadowViewport.x = 0.0f;
        shadowViewport.y = 0.0f;
        shadowViewport.width = static_cast<float>(SHADOW_MAP_SIZE);
        shadowViewport.height = static_cast<float>(SHADOW_MAP_SIZE);
        shadowViewport.minDepth = 0.0f;
        shadowViewport.maxDepth = 1.0f;
        vkCmdSetViewport(commandBuffer, 0, 1, &shadowViewport);
        
        VkRect2D shadowScissor{};
        shadowScissor.offset = {0, 0};
        shadowScissor.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE};
        vkCmdSetScissor(commandBuffer, 0, 1, &shadowScissor);
        
        // Привязываем descriptor set (для lightSpaceMatrix в UBO)
        VkDescriptorSet* currentDescriptorSet = &descriptorSets1[currentFrame];
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipelineLayout, 0, 1, currentDescriptorSet, 0, nullptr);
        
        // Рендерим кубы в shadow map
        VkBuffer vertexBuffers[] = {vertexBuffer};
        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);
        vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT16);
        
        // Первый куб
        vkCmdPushConstants(commandBuffer, shadowPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstants1);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(CubeGeometry::indices.size()), 1, 0, 0, 0);
        
        // Второй куб
        vkCmdPushConstants(commandBuffer, shadowPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstants2);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(CubeGeometry::indices.size()), 1, 0, 0, 0);
        
        // Плоскость (необязательно для теней, но нужна для правильного depth)
        VkBuffer planeVertexBuffers[] = {planeVertexBuffer};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, planeVertexBuffers, offsets);
        vkCmdBindIndexBuffer(commandBuffer, planeIndexBuffer, 0, VK_INDEX_TYPE_UINT16);
        vkCmdPushConstants(commandBuffer, shadowPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstantsPlane);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(PlaneGeometry::indices.size()), 1, 0, 0, 0);
        
        vkCmdEndRenderPass(commandBuffer);
    }

    // ============== MAIN PASS ==============
    // Основной рендеринг с использованием shadow map
    {
        VkRenderPassBeginInfo renderPassInfo{};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        renderPassInfo.renderPass = renderPass;
        renderPassInfo.framebuffer = swapChainFramebuffers[imageIndex];
        renderPassInfo.renderArea.offset = {0, 0};
        renderPassInfo.renderArea.extent = swapChainExtent;

        std::array<VkClearValue, 2> clearValues{};
        clearValues[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};
        clearValues[1].depthStencil = {1.0f, 0};
        renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
        renderPassInfo.pClearValues = clearValues.data();

        vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

        VkViewport viewport{};
        viewport.x = 0.0f;
        viewport.y = 0.0f;
        viewport.width = (float) swapChainExtent.width;
        viewport.height = (float) swapChainExtent.height;
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

        VkRect2D scissor{};
        scissor.offset = {0, 0};
        scissor.extent = swapChainExtent;
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

        // Выбираем descriptor set
        VkDescriptorSet* currentDescriptorSet;
        if (renderMode == 1) {
            currentDescriptorSet = &descriptorSets1[currentFrame];
        } else if (renderMode == 2) {
            currentDescriptorSet = &descriptorSets2[currentFrame];
        } else {
            currentDescriptorSet = &descriptorSets1[currentFrame];
        }
        
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, currentDescriptorSet, 0, nullptr);

        // Рисуем кубы
        VkBuffer vertexBuffers[] = {vertexBuffer};
        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);
        vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT16);
        
        // Первый куб
        vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstants1);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(CubeGeometry::indices.size()), 1, 0, 0, 0);
        
        // Второй куб
        vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstants2);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(CubeGeometry::indices.size()), 1, 0, 0, 0);
        
        // Рисуем плоскость
        VkBuffer planeVertexBuffers[] = {planeVertexBuffer};
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, planeVertexBuffers, offsets);
        vkCmdBindIndexBuffer(commandBuffer, planeIndexBuffer, 0, VK_INDEX_TYPE_UINT16);
        vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstants), &pushConstantsPlane);
        vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(PlaneGeometry::indices.size()), 1, 0, 0, 0);

        vkCmdEndRenderPass(commandBuffer);
    }

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffer!");
    }
}

/*
    отрисовывает один кадр: получает изображение, записывает команды, отправляет на экран
*/
void VulkanCubeApplication::drawFrame() {
    vkWaitForFences(device, 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX);

    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(device, swapChain, UINT64_MAX, imageAvailableSemaphores[currentFrame], VK_NULL_HANDLE, &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapChain();
        return;
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    vkResetFences(device, 1, &inFlightFences[currentFrame]);

    updateUniformBuffer(currentFrame);

    vkResetCommandBuffer(commandBuffers[currentFrame], /*VkCommandBufferResetFlagBits*/ 0);
    recordCommandBuffer(commandBuffers[currentFrame], imageIndex);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[] = {imageAvailableSemaphores[currentFrame]};
    VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;

    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffers[currentFrame];

    VkSemaphore signalSemaphores[] = {renderFinishedSemaphores[currentFrame]};
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    if (vkQueueSubmit(graphicsQueue, 1, &submitInfo, inFlightFences[currentFrame]) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit draw command buffer!");
    }

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;

    VkSwapchainKHR swapChains[] = {swapChain};
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;

    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(presentQueue, &presentInfo);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized) {
        framebufferResized = false;
        recreateSwapChain();
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}
