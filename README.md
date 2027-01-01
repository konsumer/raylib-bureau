# raylib-bureau

A template for games with [raylib](https://www.raylib.com/), and a UI in React with [Bureau](https://bureau.tubatuba.net/). Save a file in `src/ui/`, and the game changes as it runs. It builds for Mac, Linux, Windows, the web and Android.

## Start

Make your own repo with **Use this template** on GitHub, get [what you need](#what-you-need), and then:

```sh
deno run dev
```

The first time takes a bit. After that, try these:

1. Change some text in `src/ui/App.tsx`, and save it.
2. Change a color in `src/ui/looks.ts`.
3. Change `DrawCube` in `src/main.cpp`, close the game, and run it again. C++ has no live-reload.

## Your game

| File              | What it is                                                               |
| ----------------- | ------------------------------------------------------------------------ |
| `src/main.cpp`    | The game, in C++ with raylib                                             |
| `src/ui/App.tsx`  | The UI, in React                                                         |
| `src/ui/game.ts`  | What the two know of each other                                          |
| `src/ui/looks.ts` | The colors, type and bevels of the UI                                    |
| `src/assets/`     | Your files. The UI has them as `/file.png`, and C++ as `assets/file.png` |

The rest is the build, and the glue in `src/lib/`, and you can leave it alone.

### From C++ to the UI

Give the UI its state in each frame:

```cpp
ui.setState({{"score", score}});
```

Add `score: number` to `State` in `src/ui/game.ts`, and use it:

```tsx
const { score } = useGame()
```

### From the UI to C++

Give it a function, before the first frame:

```cpp
ui.on("addScore", [this](Ui::Args args) { score += args[0].get<int>(); });
```

Add `addScore(points: number): void` to `Functions` in `src/ui/game.ts`, and call it:

```tsx
<Button onPress={() => game.addScore(10)}>More</Button>
```

### More

- `ui.pointer` is the mouse or a finger, where the UI is not in the way. Use it in place of raylib's own, or a click on a button is a click in the game too.
- `useSaved('name', name, game.setName)` keeps a value for the next time.
- A control with `navigable` can be reached with a gamepad.
- Bureau's other controls are in `.deps/bureau/kit/`: `Dialog`, `Tabs`, `Select`, `Checkbox`, `Chart`, `Meter` and more.

## Build

| Command                  | What it makes                                                                |
| ------------------------ | ---------------------------------------------------------------------------- |
| `deno run dev`           | The game, with live-reload                                                   |
| `deno run build`         | The game for players, for the computer you are on, in `build/native/game/`   |
| `deno run web`           | The game for a browser, on http://localhost:8080. It is in `build/web/site/` |
| `deno run build:android` | `android/app/build/outputs/apk/release/app-release.apk`                      |
| `deno run check`         | Checks the types                                                             |
| `deno run fmt`           | Formats everything                                                           |

GitHub builds all of them for each pull request. To put the web one on GitHub Pages too, set **Settings > Pages > Source** to GitHub Actions. Each push to `main` updates it.

### Release

1. Change `version` in `deno.json`, and push it.
2. Make a [release](https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository) on GitHub.

GitHub builds the game for Mac, Linux, Windows, the web and Android, and adds them to the release. It takes about 15 minutes.

- The web one can go on [itch.io](https://itch.io/) as it is.
- So that Android can update the game from one release to the next, give GitHub your key once. Keep a copy of that file: `base64 < ~/.android/debug.keystore | gh secret set ANDROID_KEYSTORE`
- Mac and Windows warn players about a game that is not signed. On a Mac, they allow it in **System Settings > Privacy & Security**.

### What you need

[CMake](https://cmake.org/) 3.24, [Ninja](https://ninja-build.org/), [Deno](https://deno.com/), git, and a C++20 compiler.

- **Mac** (Apple silicon or Intel): `xcode-select --install && brew install cmake ninja deno`
- **Linux** (x64, or arm64 like a 64-bit Raspberry Pi): also what raylib's window needs. The list for Debian, Ubuntu and Raspberry Pi OS is in `.github/workflows/build.yml`
- **Windows** (x64): Visual Studio 2022, and its _x64 Native Tools_ prompt to run the commands in. Also [MSYS2](https://www.msys2.org/), with `pacman -S make` run in its shell
- **Web**: [emscripten](https://emscripten.org/)
- **Android**: Java 17 or later, and the SDK with `ndk;27.2.12479018` and `cmake;3.31.6`

CMake gets raylib and Bureau. To move to another version, change it in `tools/cmake/Findraylib.cmake` or `tools/cmake/Findbureau.cmake`.

### Make it yours

- The title is in `src/main.cpp`, `src/web/shell.html`, and for Android in `strings.xml`. Settings are saved under the one in `src/main.cpp`
- Android's id, `com.example.raylibbureau`, is in `android/app/build.gradle.kts`

## What to know

- The first build for the web, Android, Linux and Windows is slow, because it builds [Hermes](https://github.com/facebook/hermes), the JS engine. It stays in `.deps/`, for the next one.
- Only `deno run dev` has live-reload, so there is none on the web or Android.
- The web build uses threads, and a browser only allows those with [two headers](https://web.dev/articles/coop-coep). `src/web/coi.js` adds them on a host that can't, like GitHub Pages. Any host needs https.
- Chinese, Japanese and Korean fonts are 33 MB, so the web and Android leave them out. Add `-DGAME_CJK_FONTS=ON` to have them.
- On Android, raylib has no keyboard on the screen, so text fields need a real one. It only builds for arm64.
- On Linux with arm64, like a Raspberry Pi 4 or 5, it draws with OpenGL ES 3.0. The first build takes a while there.
- There is no iOS, because raylib has none.
