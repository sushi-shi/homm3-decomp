{
  description = "Heroes of Might and Magic III Complete: build with Visual C++ 6.0 SP3 under Wine";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/64c08a7ca051951c8eae34e3e3cb1e202fe36786";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      release = "https://github.com/sushi-shi/homm3-decomp/releases/download/toolchain-vc6-sp3";

      # A release archive with one top directory, unpacked into the store.
      unpack = name: url: sha256: pkgs.runCommand name {
        src = pkgs.fetchurl { inherit url sha256; };
      } ''
        mkdir -p "$out"
        tar xf "$src" -C "$out" --strip-components=1
      '';

      # Visual C++ 6.0 SP3 with the DirectX 7 SDK (September 1999) laid over
      # its DirectX 5 files, as published with the decompilation.
      toolchain = unpack "homm3-toolchain-vc6-sp3" "${release}/homm3-toolchain-vc6-sp3.tar.xz"
        "9fd1b3b3df143b03a5f9f50184058b9d2edfc02d0520a71164e9d1866ed61bc9";

      # The MFC 4.2 SP3 headers and library the editors use ahead of the
      # toolchain's own MFC.
      mfc = unpack "homm3-mfc42-sp3" "${release}/homm3-mfc42-sp3.tar.xz"
        "9d76a8054fb74d2ba5258c5a3671659ca90656e3de1860ede69432c32088352a";

      # The compilers the original build used for its libraries: Visual C++
      # 5.0 SP3 for Victor, and 6.0 RTM for zlib, whose archive holds only
      # bin/ and uses the SP3 toolchain's headers and libraries.
      vc5 = unpack "gruntz-toolchain-vc50"
        "https://github.com/sushi-shi/gruntz-decomp/releases/download/toolchain-vc50-sp3-r3/gruntz-toolchain-vc50.tar.xz"
        "sha256-sZgl957g2+6wlrAPxIa1OcaDqlcG8PXsXVOKWc5KeZ8=";
      rtm-bin = unpack "homm3-toolchain-vc6-rtm-bin" "${release}/homm3-toolchain-vc6-rtm.tar.xz"
        "8c08cc2c62fd55ba8a4380c479ffc0ecee3f8073237b2ea757518082212397b5";
      rtm = pkgs.runCommand "homm3-toolchain-vc6-rtm" { } ''
        mkdir -p "$out/msvc"
        ln -s ${rtm-bin}/msvc/bin "$out/msvc/bin"
        for folder in include lib lib-rtm mfc; do
          ln -s ${toolchain}/msvc/$folder "$out/msvc/$folder"
        done
      '';

      # The original link's runtime, which decides the order of the imports.
      msvcrt = pkgs.fetchurl {
        url = "${release}/MSVCRT-6.00.8397.DLL";
        sha256 = "2d5670881a6d13a100e37da297f6eeb876f68b63073a28eb5d650625c60f9bf7";
      };

      tools = [
        pkgs.cmake
        pkgs.ninja
        pkgs.python3
        pkgs.wineWow64Packages.staging
      ];

      # What the CMake build reads from the environment. Wine keeps its
      # prefix inside the build directory, so the build does not touch
      # ~/.wine, and stays quiet about Mono and Gecko.
      environment = ''
        export HOMM3_MSVC_DIR="${toolchain}/msvc"
        export HOMM3_MSVC_OVERLAYS="${mfc}"
        export HOMM3_MSVC5_DIR="${vc5}/msvc"
        export HOMM3_MSVC6_RTM_DIR="${rtm}/msvc"
        export HOMM3_MSVCRT="${msvcrt}"
        export HOMM3_FAKETIME_LIB="${pkgs.libfaketime}/lib/libfaketime.so.1"
        export WINEPREFIX="''${WINEPREFIX:-$PWD/build/wineprefix}"
        export WINEDEBUG="''${WINEDEBUG:--all}"
        export WINEDLLOVERRIDES="''${WINEDLLOVERRIDES:-mscoree,mshtml=}"
      '';

      # A command run in the root of the source tree with the user's own
      # executables; `text` configures and builds.
      command = name: usage: text: pkgs.writeShellApplication {
        inherit name;
        runtimeInputs = tools;
        text = ''
          if [ "$#" -lt 1 ] || [ ! -f "$1" ]; then
            echo "usage: ${usage}" >&2
            echo "Run it in the source tree, with your own English GOG Complete executables." >&2
            exit 2
          fi
          if [ ! -f CMakeLists.txt ] || [ ! -d src/Game ]; then
            echo "${name}: run this in the root of the source tree" >&2
            exit 2
          fi
          mkdir -p build
          ${environment}
          toolchains=(-DHOMM3_MSVC_DIR="$HOMM3_MSVC_DIR"
                      -DHOMM3_MSVC_OVERLAYS="$HOMM3_MSVC_OVERLAYS"
                      -DHOMM3_MSVC5_DIR="$HOMM3_MSVC5_DIR"
                      -DHOMM3_MSVC6_RTM_DIR="$HOMM3_MSVC6_RTM_DIR")
          ${text}
        '';
      };

      # The game into build/, and both editors when their executables follow.
      build = command "homm3-build"
        "nix run . -- /path/to/HEROES3.EXE [/path/to/h3maped.exe /path/to/h3ccmped.exe]" ''
          options=(-DHOMM3_GAME_EXE="$(realpath "$1")")
          targets=(--target Heroes3)
          built=build/src/Game/HEROES3.EXE
          if [ "$#" -eq 3 ]; then
            options+=(-DHOMM3_H3MAPED_EXE="$(realpath "$2")" -DHOMM3_H3CCMPED_EXE="$(realpath "$3")")
            targets=()
            built="$built build/src/Editor/h3maped.exe build/src/CampaignEditor/h3ccmped.exe"
          elif [ "$#" -ne 1 ]; then
            echo "homm3-build: give the game alone or with both editors" >&2
            exit 2
          fi
          cmake -S . -B build -G Ninja "''${toolchains[@]}" "''${options[@]}"
          cmake --build build "''${targets[@]}"
          wineserver -k >/dev/null 2>&1 || true
          echo "Built $built"
        '';

      # The game as the original build compiled and linked it, into build/exact/.
      exact = command "homm3-exact" "nix run .#exact -- /path/to/HEROES3.EXE" ''
          cmake -S . -B build/exact -G Ninja -DHOMM3_REPRODUCIBLE=ON "''${toolchains[@]}" \
            -DHOMM3_MSVCRT="$HOMM3_MSVCRT" -DHOMM3_FAKETIME_LIB="$HOMM3_FAKETIME_LIB" \
            -DHOMM3_GAME_EXE="$(realpath "$1")"
          cmake --build build/exact --target Heroes3
          WINEPREFIX="$PWD/build/exact/vc6-wine/prefix" wineserver -k >/dev/null 2>&1 || true
          sha256sum build/exact/src/Game/HEROES3.EXE
        '';
    in {
      packages.${system} = {
        default = build;
        inherit exact;
      };

      apps.${system} = {
        default = { type = "app"; program = "${build}/bin/homm3-build"; };
        exact = { type = "app"; program = "${exact}/bin/homm3-exact"; };
      };

      devShells.${system}.default = pkgs.mkShell {
        name = "homm3-source";
        packages = tools;
        shellHook = environment;
      };
    };
}
