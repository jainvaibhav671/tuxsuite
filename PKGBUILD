pkgname=tuxsuite
pkgver=0.1.0
pkgrel=1
pkgdesc="PowerToys-style utilities for Linux"
arch=('x86_64')
url="https://github.com/example/tuxsuite"
license=('MIT')
depends=('qt6-base' 'tesseract' 'sqlite')
makedepends=('cmake')
source=("${pkgname}-${pkgver}.tar.gz::https://github.com/example/tuxsuite/archive/refs/tags/v${pkgver}.tar.gz")
sha256sums=('SKIP')

build() {
    cmake -B build -S ${pkgname}-${pkgver} -DCMAKE_BUILD_TYPE=Release
    cmake --build build
}

package() {
    DESTDIR="${pkgdir}" cmake --install build
}
