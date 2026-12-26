# The Switch build's tools: devkitA64, libnx and its portlibs, and Clang,
# which compiles the game's sources. GCC has no Visual C++ bit-field
# layout (-mms-bitfields) for AArch64 (docs/switch.md).
FROM devkitpro/devkita64:latest
ADD https://apt.llvm.org/llvm-snapshot.gpg.key /etc/apt/trusted.gpg.d/apt.llvm.org.asc
RUN chmod 644 /etc/apt/trusted.gpg.d/apt.llvm.org.asc \
 && echo "deb http://apt.llvm.org/bookworm/ llvm-toolchain-bookworm-19 main" > /etc/apt/sources.list.d/llvm.list \
 && apt-get update && apt-get install -y --no-install-recommends clang-19 lld-19 \
 && rm -rf /var/lib/apt/lists/*
