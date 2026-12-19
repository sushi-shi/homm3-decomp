{
  description = "Heroes of Might and Magic III Complete: build with Visual C++ 6.0 SP3 under Wine";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/64c08a7ca051951c8eae34e3e3cb1e202fe36786";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };

      # Visual C++ 6.0 SP3 with the DirectX 7 SDK (September 1999) laid over
      # its DirectX 5 files, as published with the decompilation.
      toolchain = pkgs.runCommand "homm3-toolchain-vc6-sp3" {
        src = pkgs.fetchurl {
          url = "https://github.com/sushi-shi/homm3-decomp/releases/download/toolchain-vc6-sp3/homm3-toolchain-vc6-sp3.tar.xz";
          sha256 = "9fd1b3b3df143b03a5f9f50184058b9d2edfc02d0520a71164e9d1866ed61bc9";
        };
      } ''
        mkdir -p "$out"
        tar xf "$src" -C "$out" --strip-components=1
      '';

      tools = [
        pkgs.cmake
        pkgs.ninja
        pkgs.python3
        pkgs.wineWow64Packages.staging
      ];

      # Wine keeps its prefix inside the build directory, so the build does
      # not touch ~/.wine, and stays quiet about Mono and Gecko.
      environment = ''
        export HOMM3_MSVC_DIR="${toolchain}/msvc"
        export WINEPREFIX="''${WINEPREFIX:-$PWD/build/wineprefix}"
        export WINEDEBUG="''${WINEDEBUG:--all}"
        export WINEDLLOVERRIDES="''${WINEDLLOVERRIDES:-mscoree,mshtml=}"
      '';

      build = pkgs.writeShellApplication {
        name = "homm3-build";
        runtimeInputs = tools;
        text = ''
          if [ "$#" -lt 1 ] || [ ! -f "$1" ]; then
            echo "usage: nix run . -- /path/to/HEROES3.EXE [/path/to/h3maped.exe /path/to/h3ccmped.exe]" >&2
            echo "Run it in the source tree, with your own English GOG Complete executables." >&2
            exit 2
          fi
          if [ ! -f CMakeLists.txt ] || [ ! -d src/Game ]; then
            echo "homm3-build: run this in the root of the source tree" >&2
            exit 2
          fi
          game="$(realpath "$1")"
          mkdir -p build
          ${environment}
          options=(-DHOMM3_MSVC_DIR="$HOMM3_MSVC_DIR" -DHOMM3_GAME_EXE="$game")
          targets=(--target Heroes3)
          if [ "$#" -ge 3 ]; then
            options+=(-DHOMM3_H3MAPED_EXE="$(realpath "$2")" -DHOMM3_H3CCMPED_EXE="$(realpath "$3")")
            targets=()
          fi
          cmake -S . -B build -G Ninja "''${options[@]}"
          cmake --build build "''${targets[@]}"
          wineserver -k >/dev/null 2>&1 || true
          echo "Built build/src/Game/HEROES3.EXE"
        '';
      };
    in {
      packages.${system}.default = build;

      apps.${system}.default = {
        type = "app";
        program = "${build}/bin/homm3-build";
      };

      devShells.${system}.default = pkgs.mkShell {
        name = "homm3-source";
        packages = tools;
        shellHook = environment;
      };
    };
}
