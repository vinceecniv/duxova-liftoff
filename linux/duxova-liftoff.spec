# Packs what `cmake --install` made in out/root; see linux/rpm.sh.
Name:           duxova-liftoff
Version:        0.1
Release:        1%{?dist}
Summary:        Make a USB drive with Duxova that already knows you
License:        MIT AND Apache-2.0
URL:            https://github.com/duxova/liftoff
Vendor:         Duxova
Requires:       polkit efibootmgr util-linux qt6-qtsvg
%global debug_package %{nil}

%description
Duxova Liftoff looks at this computer, downloads Duxova and makes a USB drive that brings your choices along.

%prep
%setup -cT
cp /src/LICENSE /src/LICENSES/*.txt .

%install
cp -a /src/out/root/. %{buildroot}/

%files
%license LICENSE *.txt
%{_bindir}/duxova-liftoff
%{_libexecdir}/duxova-liftoff/
%{_datadir}/applications/*.desktop
%{_datadir}/metainfo/*.metainfo.xml
%{_datadir}/polkit-1/actions/*.policy
%{_datadir}/icons/hicolor/scalable/apps/*.svg
