{
  description = "Heroes of Might and Magic III Complete for Win32 with VC6 or C++17";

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

      tools = [ pkgs.cmake pkgs.ninja pkgs.python3 ];
      wine = pkgs.wineWow64Packages.staging;
      llvmTools = with pkgs.llvmPackages_21; [ clang-unwrapped llvm lld ];

      sdk = ''
        export HOMM3_MSVC_DIR="${toolchain}/msvc"
        export HOMM3_MSVC_OVERLAYS="${mfc}"
      '';
      wineEnv = ''
        export WINEPREFIX="$PWD/build/wineprefix"
        export WINEDEBUG="''${WINEDEBUG:--all}"
        export WINEDLLOVERRIDES="''${WINEDLLOVERRIDES:-mscoree,mshtml=}"
      '';

      # Keep the two toolchains in separate CMake caches. Both accept the
      # same selection of programs and optional original artwork.
      build = cxx17: pkgs.writeShellApplication {
        name = "homm3-build";
        runtimeInputs = tools ++ (if cxx17 then llvmTools else [ wine ]);
        text = ''
          if [ ! -f CMakeLists.txt ] || [ ! -f tools/retail_inputs.py ] || [ ! -d src/Game ]; then
            echo "homm3-build: run this in the root of the engine tree" >&2
            exit 2
          fi
          dir=${if cxx17 then "build/cxx17" else "build"}
          mkdir -p "$dir"
          ${sdk}
          ${pkgs.lib.optionalString (!cxx17) wineEnv}
          names="game, h3maped, h3ccmped or all"
          declare -A exe=()
          check=ON
          if [ "$#" -eq 0 ]; then
            set -- game
          fi
          for argument in "$@"; do
            case "$argument" in
              -h | --help)
                echo "usage: nix run .${pkgs.lib.optionalString cxx17 "#cxx17"} -- [game | h3maped | h3ccmped | all | /path/to/executable]..."
                exit 0 ;;
              all) keys=(game h3maped h3ccmped) ;;
              game | heroes3 | HEROES3) keys=(game) ;;
              h3maped | maped | mapeditor) keys=(h3maped) ;;
              h3ccmped | ccmped | campaigneditor) keys=(h3ccmped) ;;
              *)
                if [ ! -f "$argument" ]; then
                  echo "homm3-build: $argument is neither a program ($names) nor a file" >&2
                  exit 2
                fi
                found=$(python3 tools/retail_inputs.py --identify "$argument")
                key=''${found% *}
                if [ -n "''${exe[$key]:-}" ]; then
                  echo "homm3-build: two executables of $key: ''${exe[$key]} and $argument" >&2
                  exit 2
                fi
                exe[$key]=$(realpath "$argument")
                if [ "''${found#* }" != pinned ]; then
                  check=OFF
                fi
                continue ;;
            esac
            for key in "''${keys[@]}"; do
              exe[$key]=''${exe[$key]:-}
            done
          done
          options=(-DHOMM3_CHECK_EXECUTABLES="$check"
                   -DHOMM3_CXX17=${if cxx17 then "ON" else "OFF"}
                   -DHOMM3_WARNINGS_AS_ERRORS=ON
                   -DHOMM3_MSVC_DIR="$HOMM3_MSVC_DIR"
                   -DHOMM3_MSVC_OVERLAYS="$HOMM3_MSVC_OVERLAYS")
          targets=()
          built=()
          for key in game h3maped h3ccmped; do
            options+=("-DHOMM3_''${key^^}_EXE=''${exe[$key]:-}")
            if [ -v "exe[$key]" ]; then
              case $key in
                game) targets+=(Heroes3); built+=("$dir"/src/Game/HEROES3.EXE) ;;
                h3maped) targets+=(MapEditor); built+=("$dir"/src/Editor/h3maped.exe) ;;
                h3ccmped) targets+=(CampaignEditor)
                          built+=("$dir"/src/CampaignEditor/h3ccmped.exe) ;;
              esac
              if [ -z "''${exe[$key]}" ]; then
                built[-1]+=" (placeholder pictures)"
              fi
            fi
          done
          cmake -S . -B "$dir" -G Ninja "''${options[@]}"
          cmake --build "$dir" --target "''${targets[@]}"
          printf 'Built %s\n' "''${built[@]}"
        '';
      };

      vc6 = build false;
      cxx17 = build true;
      app = package: { type = "app"; program = "${package}/bin/homm3-build"; };

      # The POSIX build of docs/porting.md for 32-bit Linux, with the Clang
      # of nixpkgs' i686 package set: the `linux` preset configured, built
      # and tested in build/linux of this checkout. Clang is the compiler of
      # the browser build too, and GCC has no switch for its warning on the
      # game's narrow enum bit-fields. HOMM3_DATA names an installed game
      # for the resource tests; without it they are skipped. Arguments go
      # to the build step, for example -j4.
      p32 = pkgs.pkgsi686Linux;
      linuxTools = [ pkgs.cmake pkgs.ninja pkgs.pkg-config ];
      # The game's window, input, sound and movies, built for i686.
      linuxLibraries = [ p32.sdl3 p32.ffmpeg-headless ];
      linuxPrefix = pkgs.lib.concatMapStringsSep ":" pkgs.lib.getDev linuxLibraries;
      linuxPkgConfig = pkgs.lib.makeSearchPath "lib/pkgconfig" (map pkgs.lib.getDev linuxLibraries);
      # nixpkgs' hardening without the overflow checks the game was built without.
      linuxHardening = "bindnow format pic relro stackclashprotection strictoverflow";
      linux = pkgs.writeShellApplication {
        name = "homm3-linux";
        runtimeInputs = linuxTools ++ [ p32.clang ];
        text = ''
          if [ ! -f CMakePresets.json ] || [ ! -d src/ResourceManager ]; then
            echo "homm3-linux: run this in the root of the engine tree" >&2
            exit 2
          fi
          export CC=${p32.clang}/bin/clang CXX=${p32.clang}/bin/clang++
          # The game is built without overflow checks, as it was (cmake/posix.cmake).
          export NIX_HARDENING_ENABLE="${linuxHardening}"
          export CMAKE_PREFIX_PATH="${linuxPrefix}''${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
          cmake --preset linux
          cmake --build --preset linux "$@"
          ctest --preset linux
        '';
      };

      # The same build and its data-free tests in the Nix sandbox.
      linuxCheck = p32.clangStdenv.mkDerivation {
        pname = "homm3-linux-check";
        version = "0";
        src = builtins.path {
          path = ./.;
          name = "homm3-linux-source";
          filter = path: type:
            let relative = pkgs.lib.removePrefix (toString ./. + "/") (toString path); in
            pkgs.lib.any (kept: relative == kept || pkgs.lib.hasPrefix (kept + "/") relative)
              [ "CMakeLists.txt" "cmake" "include" "src" "tests" "vendor" ];
        };
        nativeBuildInputs = linuxTools;
        buildInputs = linuxLibraries;
        hardeningDisable = [ "fortify" "stackprotector" ];
        cmakeFlags = [ "-DHOMM3_PLATFORM=POSIX" "-DHOMM3_WARNINGS_AS_ERRORS=ON" "-DHOMM3_DATA=" ];
        doCheck = true;
        installPhase = ''
          install -Dm755 tests/homm3_platform_tests "$out/bin/homm3_platform_tests"
          install -Dm755 tests/homm3_resources "$out/bin/homm3_resources"
        '';
      };
    in {
      packages.${system} = {
        default = vc6;
        inherit vc6 cxx17 linux;
      };

      apps.${system} = {
        default = app vc6;
        vc6 = app vc6;
        cxx17 = app cxx17;
        linux = { type = "app"; program = "${linux}/bin/homm3-linux"; };
      };

      checks.${system}.linux = linuxCheck;

      devShells.${system} = {
        default = pkgs.mkShell {
          name = "homm3-engine";
          packages = tools ++ llvmTools ++ [ wine ];
          shellHook = sdk + wineEnv;
        };
        # `cmake --preset linux` with the i686 Clang.
        linux = (p32.mkShell.override { stdenv = p32.clangStdenv; }) {
          name = "homm3-linux";
          nativeBuildInputs = linuxTools;
          buildInputs = linuxLibraries;
          hardeningDisable = [ "fortify" "stackprotector" ];
        };
      };
    };
}
