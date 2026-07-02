# Story Royale Engine - Vulkan
Hello! This is a project that integrates Vulkan with the Story Royale's Engine's render interface, letting you run Vulkan in games made with the engine as an external driver.

You may obviously know it, but, Vulkan is a low-level graphics API that's made to let you have more control over the GPU compared to something like OpenGL, it's similar to Direct3D 12 (which is part of one of the engine's render drivers available)

However, this is an **external** render driver, meaning that it is not in the engine itself, and thus must be specified in your game with the external render driver hint (or by modifying the source code for this engine and integrating all of this code there c:)

### But.. Why did I do this?

- One part is, experience: I had tried Vulkan 2 times, though I had only made a single colored triangle, so I wanted to have a better knowledge of Vulkan's usage and graphics in general *(which I've been SOOO obsessed with recently)* by implementing the whole engine rendering interface for this API.

- Another part is, curiosity: Would it be worth it to use Vulkan? Instead of having D3D12? Or have another "joke" renderer? Or would it be faster than D3D12 according to people who say that it is better??? Performance shouldn't matter that much for a simple 2D game engine that has a simple batched 2D renderer, but the curiosity is still there.

### So, why is it not in the main engine repository?

- The results were: Everything worked! The game renders! Yayyy!! I've finally dominated Vulkan!!!
- However, although it's codebase doesn't seem that bad, compared to other codebases of mine, **I don't want to maintain it**
- These render drivers were made for fun afterwards, it's the same reason I don't use D3D12 by default in the engine.
- The performance was fine, which was slightly better than the OpenGL drivers, specially on Linux, but on Windows, D3D12 and 11 still wins, at least, on my main hardware that includes an AMD GPU, although on my school laptop, in which OpenGL is more favored than D3D, Vulkan actually is faster.
- It's a simple 2D game engine though so there isn't that much to squeeze out, but I still haven't done that much profiling.
- Direct3D is just better to use for Windows platforms, in my opinion. D3D11 is still the preferred driver.
- I need to improve my OpenGL render driver PLEASEESEE...

These are probably weak points, but just to tell that I can STILL change my opinion, and put this render driver into the engine's main repository, even after the release of the game (if I ever release it...): Working on this made me think way better on how the GPU pipeline works and operates, and it made me realize on flaws that are still present in my current rendering interface.

Just note that this project uses Vulkan 1.0 (with only the Surface/Swapchain extensions), so it is compatible with practically any hardware that supports Vulkan. However, I'm also thinking on adding support for 1.3 (and the extensions that were standarized in that version), for supporting features like dynamic rendering and dynamic primitive topologies...

## Getting started

Using the external render driver is very simple. First of, have the repository with you: Clone it or download it, and put it in your project.

In your project's `CMakeLists.txt`, link with srevulkan:

``` cmake
...

add_subdirectory(srevulkan)
target_link_libraries(${GAME_PROJECT_NAME} PRIVATE sre_vulkan)

...
```
> Note that you'll need the Vulkan headers and a Vulkan compatible GPU to compile and run the game with Vulkan respectively. Getting the Vulkan headers can be done by downloading the Vulkan SDK on Windows, or on linux, by just simply installing something like `Vulkan-Headers`. The backend doesn't link with Vulkan's static loader libary, but having the Vulkan SDK installed is very recommended.

Now, after configuring the CMake project, in your game, include the Vulkan backend:

``` c++
#include <Core/Render.h>
#include <Hints.h>
...

#include <srevk.h>
SRE_EXPORT_HINT const sre_RenderDriverData* SRE_HINT_EXTERN_RENDERDRIVER = &srevk;
SRE_EXPORT_HINT int SRE_HINT_SDL_WINDOWFLAGS = SDL_WINDOW_VULKAN; // You need the SDL_WINDOW_VULKAN flag, otherwise, Vulkan won't run. I still need other ways for better supporting this though...

```

Now, just compile and run your game, and if your hardware supports it, the game should run correctly with Vulkan.

## Infrastructure

*Coming soon?? Maybe? This section will provide information about the internals of this render driver and the challenges that I had to deal with.*