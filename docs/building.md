# Build Particle from source

Use macOS on Apple Silicon, the Xcode command-line tools, Make, Git, and Python 3.12 or newer. For the graphical viewer, install pkg-config, SDL2, SDL2_ttf, and a Vulkan loader with a MoltenVK driver. The rolling validation smoke also requires the Khronos Vulkan validation layer.

Extract the Particle source archive, then run these commands from the directory containing the extracted `particle_sim` folder. The build uses this exact [fabriC revision](https://github.com/calebsv19/cosm-fabriC/tree/ba91a3b4f5f0df4f980af5541c99b6a0328b8255) for shared headers and the native viewer.

```sh
git clone https://github.com/calebsv19/cosm-fabriC.git shared
git -C shared checkout --detach ba91a3b4f5f0df4f980af5541c99b6a0328b8255
cd particle_sim
```

The source archive includes the licensed Collide contact export under `third_party/collide-contact/`. The build finds it automatically, verifies the manifest and every file, and reads four additional pinned headers from fabriC.

```sh
output_dir="$(mktemp -d "${TMPDIR:-/tmp}/particle-build.XXXXXXXX")"
make test-p2a BUILD_DIR="$output_dir/backend"
make viewer BUILD_DIR="$output_dir/backend" VIEWER_BUILD="$output_dir/viewer"
"$output_dir/viewer/particle_sim_viewer"
```

The headless suite covers the clock, persistence, particle and contact mechanics, boundary conditions, analytical airflow, and the fixture corpus. The viewer opens in the experiment workspace. See the [workspace guide](basic_usability.md) for playback and inspection controls.

If your Vulkan installation requires an explicit driver or layer location, set `VK_DRIVER_FILES` to its MoltenVK ICD JSON and `VK_LAYER_PATH` to the directory holding its validation layer manifest. Set `VK_RENDERER_SHADER_ROOT` to the `vk_renderer` directory in the pinned fabriC checkout if the renderer needs an explicit shader location.
