{
  description = "SonoBus with a local control socket (for screen-reader friendly front ends)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-26.11";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
    in
    {
      packages.${system} = rec {
        sonobus = pkgs.callPackage ./nix/package.nix { src = self; };
        default = sonobus;
      };

      devShells.${system}.default = pkgs.mkShell {
        inputsFrom = [ self.packages.${system}.sonobus ];
      };
    };
}
