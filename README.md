# seeker_test
This experiment is related to dex project, the purpose is to learn and study the coding behind seeker mechanics. Hope it will find new math and possibility.
<br>
## Dependencies
emscripten 7.0.0
<br>
raylib 6.2
<br>
```bash
emcc -o index.html   main.c engine/sim.c engine/draw.c engine/sfx.c   -I.   libraylib.web.a   -Os -Wall -DPLATFORM_WEB   -s USE_GLFW=3   -s ASYNCIFY   -s ALLOW_MEMORY_GROWTH=1   --shell-file minshell.html
```
---

## Resolution
main window is 800 x 804 pixels

---
## Windows .exe Only
it is about this line :
<br>
```c
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN  // skip rarely used
#define NOGDI                // no GDI (Rectangle, etc.)
#define NOUSER               // no user32 names (CloseWindow, ShowCursor, ...)
```
