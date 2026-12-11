# Build with:   nix-build nix/default.nix
# In nixpkgs:   synapse = qt6Packages.callPackage ../path/to/package.nix { };
{
  lib,
  stdenv,
  cmake,
  wrapQtAppsHook,
  qtbase,
  qtdeclarative, # QtQuick + the Material style
  qtwebsockets,
  qttools, # lupdate/lrelease
  qtwayland,
  qtkeychain,
}:

stdenv.mkDerivation {
  pname = "synapse";
  version = "1.0.0";

  # In nixpkgs replace with fetchFromGitHub { ... }.
  src = lib.cleanSource ../.;

  nativeBuildInputs = [
    cmake
    wrapQtAppsHook
    qttools
  ];

  buildInputs = [
    qtbase
    qtdeclarative
    qtwebsockets
    qtkeychain
  ] ++ lib.optional stdenv.hostPlatform.isLinux qtwayland;

  cmakeFlags = [
    # The tests need a running backend (see README).
    (lib.cmakeBool "SYNAPSE_BUILD_TESTS" false)
  ];

  meta = {
    description = "Qt Quick chat client for the Synapse backend";
    mainProgram = "synapse";
    platforms = lib.platforms.linux;
    license = lib.licenses.unfree; # TODO: set the project's real license before upstreaming
  };
}
