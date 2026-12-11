{
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs, ... }: {
    devShells.x86_64-linux.default =
      let
        pkgs = import nixpkgs { system = "x86_64-linux"; };
      in
      pkgs.mkShell {
        packages = with pkgs; [
          cmake
          ninja
          pkg-config

          qt6.qtbase
          qt6.qtwebsockets
          kdePackages.qtkeychain

          libGL
        ];
        shellHook = ''
          export Qt6WebSockets_DIR="${pkgs.qt6.qtwebsockets}/lib/cmake/Qt6WebSockets"
        '';
      };
  };
}
