Name:           tuxsuite
Version:        0.1.0
Release:        1%{?dist}
Summary:        PowerToys-style utilities for Linux
License:        MIT
URL:            https://github.com/example/tuxsuite

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  tesseract-devel
BuildRequires:  sqlite-devel

%description
TuxSuite provides desktop utilities including clipboard monitoring,
system tray with clipboard history, screenshot OCR, and color picker.

%prep
%setup -q

%build
%cmake -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%files
%{_bindir}/power
%{_userunitdir}/power-daemon.service
%{_userunitdir}/power-tray.service

%changelog
* Sun May 03 2026 TuxSuite Maintainers <tuxsuite@example.com> - 0.1.0-1
- Initial release
