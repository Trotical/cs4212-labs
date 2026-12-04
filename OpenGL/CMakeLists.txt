include_directories(${CMAKE_SOURCE_DIR}/src)

add_executable(glfwExample
    glfwExample.cpp
    mesh_object.h
    sword_mesh.h
    sword_mesh.cpp
    GLSL.cpp
    GLSL.h
)

add_executable(swordViewer
    sword_main.cpp
    mesh_object.h
    sword_mesh.h
    sword_mesh.cpp
    GLSL.cpp
    GLSL.h
)

add_custom_command(TARGET swordViewer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/vertexShader_scene.glsl"
        "${CMAKE_SOURCE_DIR}/fragmentShader_scene.glsl"
        "$<TARGET_FILE_DIR:swordViewer>"
)

set(COMMON_LIBS
    GLEW::GLEW
    glfw
    PNG::PNG
    ZLIB::ZLIB
)

target_link_libraries(glfwExample PRIVATE ${COMMON_LIBS})
target_link_libraries(swordViewer PRIVATE ${COMMON_LIBS})

if(APPLE)
    set(PLATFORM_LIBS
        "-framework OpenGL"
        "-framework Cocoa"
        "-framework IOKit"
        "-framework CoreVideo"
    )
else()
    set(PLATFORM_LIBS OpenGL::GL)
endif()

target_link_libraries(glfwExample PRIVATE ${PLATFORM_LIBS})
target_link_libraries(swordViewer PRIVATE ${PLATFORM_LIBS})