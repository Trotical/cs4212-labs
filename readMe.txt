Lab: Sphere and shape additions, making flag, unit testing

How to build (hopefully)
cmake --build build --config Release --target glfwExample

cmake --build build --config Release --target glfwExample
>> .\build\OpenGL\Release\glfwExample.exe
Silver Stage Rasterizer that uses GLFW, GLEW, GLM and renders some triangle meshes

Camera Controls
W/S Move forward / backward in view Direction
A/D Move left and right
Left arrow/Right arrow is to rotate camera yaw left and right
R is to reset the position
You can click 1 and 2 to change the scene. The first one is a attempt to make my old scene 
2 is one I made that has lots of spheres, some 2d triangles, 3d triangle, and a wavy floor meshes

Both renders can use the same scene geometry and camera perspective but
the ray tracer can utilize shadows, while the single pass OpenGL cannot trace shadows
so we have to make it pretend to have a shadow.
The same is for reflections, the ray tracer can reflect rays recursively and sample the exact
surrounding's geometry. In the OpenGl rasterizer, reflections are approximated,
using the fragment shader. 

Both pipelines use lambertian and blinn-phong shading with slight differences.

The performance for the ray tracer renders per pixel, but the openGL rasterizer can
render hundreds of triangles in real time with camera navigation
