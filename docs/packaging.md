# Packaging & AUR Guide

## Arch Linux Local Package (`makepkg`)

Two `PKGBUILD` files are included in `packaging/`:
- `packaging/PKGBUILD` — builds from a tagged release tarball (`gpufetch`)
- `packaging/PKGBUILD-git` — builds directly from the `main` branch (`gpufetch-git`)

To build and install locally:

```bash
cd packaging
updpkgsums          # updates sha256sums (requires pacman-contrib)
makepkg -si         # builds .pkg.tar.zst and installs via pacman -U
```

Check package contents and run `namcap` linter:

```bash
pacman -Ql gpufetch
namcap PKGBUILD gpufetch-*.pkg.tar.zst
```

## Publishing to the AUR

1. Register an account at https://aur.archlinux.org/ and add your SSH public key (`~/.ssh/id_ed25519.pub`) in your AUR profile.
2. Verify SSH access:
   ```bash
   ssh -T aur@aur.archlinux.org
   ```
3. Clone the new AUR repository:
   ```bash
   git clone ssh://aur@aur.archlinux.org/gpufetch.git aur-gpufetch
   cd aur-gpufetch
   ```
4. Copy `packaging/PKGBUILD`, update checksums, and generate `.SRCINFO`:
   ```bash
   cp ../packaging/PKGBUILD .
   updpkgsums
   makepkg --printsrcinfo > .SRCINFO
   ```
5. Commit and push to AUR's `master` branch:
   ```bash
   git add PKGBUILD .SRCINFO
   git commit -m "Initial upload: gpufetch"
   git push -u origin master
   ```
