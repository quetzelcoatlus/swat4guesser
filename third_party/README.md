# Third-party code

Copies of the original sources, so the project builds without downloads or submodules. They are not modified.

| Library | Version | Source | Licence | Used for |
| --- | --- | --- | --- | --- |
| GLFW | 3.4, commit `7b6aead9fb88b3623e3b3725ebb42670cbe4c579` | <https://github.com/glfw/glfw> | zlib, `glfw/LICENSE.md` | Hidden window and OpenGL context |
| glad | 0.1.13a0, generated file | <https://github.com/Dav1dde/glad> | See the glad project; `khrplatform.h` has its own notice (MIT style) | OpenGL functions |
| stb_image_write | 1.19 | <https://github.com/nothings/stb> | Public domain or MIT, at the end of the file | Writing PNG and JPEG |

GLFW is without its `docs`, `examples` and `tests` folders, which are not needed to build it.

To update GLFW, replace the `glfw` folder with a newer release and leave out its `.git` folder.
