# The Switch build's tools: devkitA64, libnx and its portlibs, and Clang,
# which compiles the game's sources. GCC has no Visual C++ bit-field
# layout (-mms-bitfields) for AArch64 (docs/switch.md).
FROM devkitpro/devkita64:latest
ADD https://apt.llvm.org/llvm-snapshot.gpg.key /etc/apt/trusted.gpg.d/apt.llvm.org.asc
RUN chmod 644 /etc/apt/trusted.gpg.d/apt.llvm.org.asc \
 && echo "deb http://apt.llvm.org/bookworm/ llvm-toolchain-bookworm-19 main" > /etc/apt/sources.list.d/llvm.list \
 && apt-get update && apt-get install -y --no-install-recommends clang-19 lld-19 \
 && rm -rf /var/lib/apt/lists/*

# SDL3, which devkitPro has only as a branch of its fork (switch-sdl-3.4).
COPY sdl3.patch /tmp/sdl3.patch
RUN git init -q /tmp/sdl && cd /tmp/sdl \
 && git fetch -q --depth 1 https://github.com/devkitPro/SDL.git c329016c0e338ab4397ad930f83330c9fe058348 \
 && git checkout -q FETCH_HEAD && git apply /tmp/sdl3.patch \
 && /opt/devkitpro/portlibs/switch/bin/aarch64-none-elf-cmake -S . -B build \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/devkitpro/portlibs/switch \
      -DSDL_STATIC=ON -DSDL_SHARED=OFF -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF \
 && cmake --build build -j"$(nproc)" && cmake --install build \
 && rm -rf /tmp/sdl /tmp/sdl3.patch
