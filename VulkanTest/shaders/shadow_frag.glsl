/*
    Shadow Fragment Shader - пустой шейдер для shadow pass
    
    Для shadow mapping нам нужен только depth buffer, поэтому
    этот шейдер ничего не делает. Depth записывается автоматически.
*/
#version 450

void main() {
    // Ничего не делаем - depth записывается автоматически
    // Fragment shader требуется для создания pipeline, но не используется
}

