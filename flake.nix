{
  description = "Heroes III random map generator in Rust";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/64c08a7ca051951c8eae34e3e3cb1e202fe36786";
    rust-overlay = {
      url = "github:oxalica/rust-overlay/6cddd512fa2bf7231f098d3a2f92f6e4cff71e0a";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs = { nixpkgs, rust-overlay, ... }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs {
        inherit system;
        overlays = [ rust-overlay.overlays.default ];
      };

      rust = pkgs.rust-bin.nightly.latest.default.override {
        extensions = [ "rust-src" "rustfmt" "clippy" ];
      };

      # homm3-rmg-data's build script parses the game sources with Clang's
      # Python bindings; bindgen loads the same libclang (LIBCLANG_PATH).
      # The VC6 SP3 headers it parses against are supplied separately.
      extractionPython = pkgs.python3.withPackages (ps: [ ps.libclang ]);
    in {
      devShells.${system}.default = pkgs.mkShell {
        name = "homm3-rmg";
        packages = [
          rust
          extractionPython
        ] ++ (with pkgs; [
          clang-tools
          ripgrep
          ruff
          pyright
          jq
        ]);
        # The current directory's checkout wins over an inherited HOMM3_DIR
        # naming another checkout (scripts/project-root.sh).
        shellHook = ''
          HOMM3_DIR="$(${pkgs.runtimeShell} ${./scripts/project-root.sh} "$PWD")" || exit 1
          export HOMM3_DIR
          export LIBCLANG_PATH="${pkgs.llvmPackages.libclang.lib}/lib"
          export PYTHONDONTWRITEBYTECODE=1
          export PYTHONPATH="$HOMM3_DIR/scripts''${PYTHONPATH:+:$PYTHONPATH}"
        '';
      };
    };
}
