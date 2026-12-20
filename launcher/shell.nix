{ pkgs ? import <nixpkgs> {} }:

let
  # The GUI loads its display and driver libraries dynamically.
  displayLibraries = pkgs.lib.makeLibraryPath (with pkgs; [
    libGL
    libx11
    libxcursor
    libxi
    libxkbcommon
    libxrandr
    vulkan-loader
    wayland
  ]);
in
pkgs.mkShell {
  packages = with pkgs; [
    cargo
    rustc
    pkg-config
    wineWow64Packages.staging
  ];
  # Keep the same library search path when started outside nix-shell.
  NIX_LDFLAGS = "-rpath ${displayLibraries}";
}
