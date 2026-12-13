# Variable Rate Shading (NVIDIA hardware VRS) in OpenGL

This repository is a playground for me to understand and use hardware Variable Rate Shading through the `GL_NV_shading_rate_image` extension. Codes are built upon the chapters in [learnopengl.com](https://learnopengl.com/). Again, huge thanks to [Joey De Vries](https://joeydevries.com/#home) for amazing chapters and tutorials.

The screen is split in two, the left half is always shaded at full rate (1x1), the right half uses the rate you pick, so you can compare them side by side.

| Key | Right half shading rate |
|---|---|
| 1 | 1x1 (VRS off) |
| 2 / 3 | 1x2 / 2x1 |
| 4 | 2x2 |
| 5 / 6 | 2x4 / 4x2 |
| 7 | 4x4 |

`WASD` + mouse move the camera, scroll zooms.

## How it works
All the VRS code is in the `VRS_SETUP` region of `main.cpp`:
1. Check for `GL_NV_shading_rate_image` and load its functions.
2. Create the **shading rate image**: an `R8UI` texture with one texel per 16x16 pixel tile of the screen. Each texel holds a **palette index**, not a rate.
3. Fill the **palette**: palette index -> shading rate (index 0 = 1x1, index 1 = the rate picked with the keys).
4. `glEnable(GL_SHADING_RATE_IMAGE_NV)`.
5. Render into an **FBO** and blit it to the window. The shading rate image is ignored when rendering straight to the default framebuffer.

The shaders do not change at all; the hardware runs the fragment shader once per 1x1 / 2x2 / 4x4 ... block and copies the result to every pixel of that block.

## Requirements
An NVIDIA Turing (RTX 20xx) or newer GPU with an OpenGL 4.6 driver.

> [!IMPORTANT]
> Do not forget to set the working directory to ```$ProjectFileDir$``` if you are using CLion. In CLion, Run/Edit Configurations, then set Working Directory as ```$ProjectFileDir$```. Otherwise, ```shaders/basic_lighting.vs``` will not be found.
