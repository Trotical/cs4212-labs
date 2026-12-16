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
    textureLoader.cpp
    textureLoader.h
    stb_image.h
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

# Optional: copy texture images next to the executable if kept in CMAKE_SOURCE_DIR
# file(GLOB SCENE_TEXTURES "${CMAKE_SOURCE_DIR}/*.jpg" "${CMAKE_SOURCE_DIR}/*.png")
# if(SCENE_TEXTURES)
#     add_custom_command(TARGET swordViewer POST_BUILD
#         COMMAND ${CMAKE_COMMAND} -E copy_if_different
#             ${SCENE_TEXTURES}
#             "$<TARGET_FILE_DIR:swordViewer>"
#     )
# endif()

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