# SonoBus with the local control socket, built from this source tree.
# Based on the nixpkgs recipe (pkgs/by-name/so/sonobus/package.nix).
# Used by this repository's flake.nix, and by other flakes that take this
# repository as a plain source input:
#   pkgs.callPackage "${sonobus-src}/nix/package.nix" { src = sonobus-src; }
{
  lib,
  stdenv,
  src,
  pkg-config,
  autoPatchelfHook,
  alsa-lib,
  cmake,
  freetype,
  libGL,
  libx11,
  libxcursor,
  libxext,
  libxinerama,
  libxrandr,
  libjack2,
  libopus,
  curl,
  gtk3,
  copyDesktopItems,
  makeDesktopItem,
}:
stdenv.mkDerivation (finalAttrs: {
  pname = "sonobus";
  version = "1.7.2-control";

  inherit src;

  desktopItems = [
    (makeDesktopItem {
      type = "Application";
      name = "sonobus";
      desktopName = "Sonobus";
      comment = "High-quality network audio streaming";
      icon = "sonobus";
      exec = "sonobus";
      categories = [
        "Audio"
        "AudioVideo"
      ];
    })
  ];

  nativeBuildInputs = [
    autoPatchelfHook
    cmake
    pkg-config
    copyDesktopItems
  ];

  buildInputs = [
    alsa-lib
    freetype
    libjack2
    libopus
    curl
    gtk3
  ];

  runtimeDependencies = [
    libGL
    libx11
    libxcursor
    libxext
    libxinerama
    libxrandr
  ];

  env.NIX_LDFLAGS = "-rpath ${lib.makeLibraryPath finalAttrs.runtimeDependencies}";
  dontPatchELF = true; # keep the rpath above

  # JUCE asks for -flto; fat LTO objects let the link succeed here.
  env.NIX_CFLAGS_COMPILE = toString [ "-ffat-lto-objects" ];

  cmakeFlags = [
    (lib.cmakeFeature "CMAKE_CXX_STANDARD" "17")
    (lib.cmakeBool "CMAKE_CXX_STANDARD_REQUIRED" true)
  ];

  postPatch = ''
    patchShebangs linux/install.sh
  '';

  installPhase = ''
    runHook preInstall
    install -Dm755 aooserver $out/bin/sonobus-aooserver
    cd ../linux
    ./install.sh "$out"
    install -Dm444 ../images/sonobus_logo_96.png $out/share/icons/hicolor/96x96/apps/sonobus.png
    install -Dm444 ../doc/control-socket.md $out/share/doc/sonobus/control-socket.md
    runHook postInstall
  '';

  meta = {
    description = "High-quality network audio streaming, with a local control socket";
    homepage = "https://github.com/chasecichorz/sonobus";
    license = lib.licenses.gpl3Plus;
    platforms = lib.platforms.linux;
    mainProgram = "sonobus";
  };
})
