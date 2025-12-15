@echo off
echo Compiling shaders...

if not exist "shaders" mkdir shaders

"%VULKAN_SDK%\Bin\glslc.exe" -fshader-stage=vertex shaders\vert.glsl -o shaders\vert.spv
if %errorlevel% neq 0 (
    echo Failed to compile vertex shader
    pause
    exit /b 1
)

"%VULKAN_SDK%\Bin\glslc.exe" -fshader-stage=fragment shaders\frag.glsl -o shaders\frag.spv
if %errorlevel% neq 0 (
    echo Failed to compile fragment shader
    pause
    exit /b 1
)

"%VULKAN_SDK%\Bin\glslc.exe" -fshader-stage=vertex shaders\shadow_vert.glsl -o shaders\shadow_vert.spv
if %errorlevel% neq 0 (
    echo Failed to compile shadow vertex shader
    pause
    exit /b 1
)

"%VULKAN_SDK%\Bin\glslc.exe" -fshader-stage=fragment shaders\shadow_frag.glsl -o shaders\shadow_frag.spv
if %errorlevel% neq 0 (
    echo Failed to compile shadow fragment shader
    pause
    exit /b 1
)

echo Shaders compiled successfully!
pause
