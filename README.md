## dorn-driver-application

Minimal Zephyr application scaffold.

### Zephyr environment setup (Ubuntu/Debian)

If you already have a working Zephyr `west` workspace, you can skip to **Build**.

#### Host prerequisites

```sh
sudo apt update
sudo apt install --no-install-recommends \
  git cmake ninja-build gperf ccache dfu-util device-tree-compiler wget \
  python3-venv python3-dev python3-pip xz-utils file make gcc g++ \
  libsdl2-dev
```

#### Create / use a Zephyr west workspace

This app can be built from any `west` workspace. The commands below assume you have (or want) one at `/home/dev/zephyr-workspace`.

```sh
cd /home/dev/zephyr-workspace

# Python virtual environment (recommended)
python3 -m venv .venv
source .venv/bin/activate
pip install --upgrade pip
pip install west
```

Initialize/update Zephyr sources using **either** your manifest repo **or** upstream Zephyr:

```sh
# Option A: your manifest repository (recommended if you have one)
# west init -m <your_manifest_repo_url>
# west update

# Option B: upstream Zephyr
# west init -m https://github.com/zephyrproject-rtos/zephyr
# west update
```

Install Python dependencies and export the Zephyr CMake package:

```sh
pip install -r zephyr/scripts/requirements.txt
west zephyr-export
```

#### Toolchain (Zephyr SDK)

For embedded targets you typically need the Zephyr SDK installed.

- Follow the official guide: `https://docs.zephyrproject.org/latest/develop/getting_started/index.html`
- After installing, ensure your environment can find it (commonly via `ZEPHYR_SDK_INSTALL_DIR`).

### Build

This repository lives at `/home/dev/dorn-driver-workspace/dorn-driver-application`, but you can build it from your Zephyr workspace as an out-of-tree application.

From your Zephyr workspace root (where `west` is initialized):

```bash
west build -b <your_board> /home/dev/dorn-driver-workspace/dorn-driver-application
```

Examples:

```bash
west build -b native_sim /home/dev/dorn-driver-workspace/dorn-driver-application
```

### Flash

```bash
west flash
```

### What’s inside

- `CMakeLists.txt`: Standard Zephyr app CMake entrypoint
- `prj.conf`: Minimal Kconfig settings (enables `printk`)
- `src/main.c`: A simple `main()` loop


