# lib

The glue between raylib and Bureau. You don't need to change it to make a game.

| File                    | What it is                                                         |
| ----------------------- | ------------------------------------------------------------------ |
| `ui.h`                  | All that a game uses: `Ui`, and `run()`                            |
| `ui.cpp`                | Runs the UI, draws it, and passes the state and the functions      |
| `window.*`              | The window's size, in points and in pixels                         |
| `input.*`               | Mouse, touch, keys, gamepads and the clipboard, from raylib        |
| `storage.*`, `sounds.*` | The saved settings, and the sounds of the controls                 |
| `connect.ts`            | The other side of `ui.h`, in TypeScript: `connect()`, `useSaved()` |
| `stage.tsx`             | What goes around each UI                                           |
| `web/`                  | The bit of Unicode that the JS engine asks of a browser            |
