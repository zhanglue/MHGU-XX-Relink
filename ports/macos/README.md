# Relink macOS port (in progress)

Apple Silicon / macOS 13+. The runtime and resource-free App build successfully. Gameplay and networking validation remain pending.

## Layout

`overlay/` contains macOS additions and adapted Relink files. `build.py` copies the repository's tracked sources to ignored `.work/`, overlays these files, then invokes make there. The original runtime and build files are left untouched. Generated game code, dependency sources and binaries stay inside `.work/`. The App never bundles game resources.

The overlay is based on mhvuze/MHGURecomp commit `fb650bb`, compared against common ancestor `330f968`, and integrated against Relink `efe8d23`. Upstream MIT notices are retained. When updating Relink, overlapping overlay files must be reviewed and merged again; they are full source files, not automatic patches.

## Build

From the repository root:

```sh
brew install cmake pkg-config vulkan-headers molten-vk
python3 ports/macos/build.py prepare
python3 -m venv ports/macos/.work/tools/venv
ports/macos/.work/tools/venv/bin/pip install -r tools/requirements.txt
python3 ports/macos/build.py deps
python3 ports/macos/build.py app
```

Default game input: `../Resource`, containing `exefs/main` and `romfs/`. Override with `--game /absolute/path`. Use `-j 4` to limit parallel compilation.

The app is produced under `.work/app/MHGURelink.app`. The app contains the runtime, dependencies and code generator only. On first launch it asks for the external resource folder and records its path in the user data directory; resources are never copied. Generated game code is cached under the user data directory. The app uses its own bundle identifier and writes user data to `~/Library/Application Support/MHGURelink`.

## Validation so far

- Darwin platform, configuration, audio and main sources: Clang syntax checks passed.
- Cocoa settings/menu/game-code modules: Objective-C syntax checks passed.
- Relink existing INI round-trip regression test against the macOS overlay: passed.
- Full Vulkan compilation, linking, App packaging, deployment-target/dependency validation and ad hoc signature verification: passed.
- Bundled first-run generator using external resources: all 391 source files compiled and linked successfully with Apple system Python/Clang; generated library remains outside the App.
- Gameplay/network testing and interactive resource chooser: pending.

Downloads inherit standard `https_proxy`, `http_proxy` and `all_proxy` environment variables. Set these in the terminal before dependency installation when needed.

`gen` is optional for App creation: the App generates and compiles game code on first launch using Apple Command Line Tools. For development builds, `gen` followed by `build` creates a local runtime/game-code pair.

## Runtime folders

- App: `.work/app/MHGURelink.app` (can be moved to Applications).
- Resources: any external folder containing `exefs/` and `romfs/`; select it on first launch. `MHGU_DATA_DIR` overrides the chooser.
- User data: `~/Library/Application Support/MHGURelink/` (configuration, mods, saves, caches, logs and generated game code). `MHGU_HOME` overrides the working folder; saves can also use the existing SaveLocation setting.

The selected resource directory is recorded in `resources.path` inside the user data folder. Remove this file to choose another directory. An unavailable resource directory triggers the chooser again. Updating/replacing the App does not replace resources or user data. Apple Command Line Tools are required for first-run game-code compilation (`xcode-select --install`).

The app asks for the user data folder on first launch and remembers it in its macOS preferences. Use Settings → Choose User Data Folder… to change it for the next launch. Existing data is used in place, never automatically moved. The custom icon source is `overlay/extras/icon/relink-macos.png`.
