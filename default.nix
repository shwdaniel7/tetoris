# nix-build && ./result/bin/tetoris
{ pkgs ? import <nixpkgs> { } }:
pkgs.stdenv.mkDerivation {
  pname = "tetoris";
  version = "1.0";
  src = pkgs.lib.cleanSource ./.;
  makeFlags = [ "PREFIX=$(out)" ];
  doCheck = true;
  checkTarget = "teste";
  meta = { description = "Tetris de terminal com a Kasane Teto"; license = pkgs.lib.licenses.mit; mainProgram = "tetoris"; };
}
