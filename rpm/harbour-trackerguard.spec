Name:       harbour-trackerguard
Summary:    Warns when a tracking tag (AirTag, SmartTag, Tile) follows you
Version:    0.1.0
Release:    1
License:    BSD-3-Clause
Group:      Applications/System
URL:        https://github.com/inktvis-com/harbour-trackerguard
Source0:    %{name}-%{version}.tar.bz2

Requires:   sailfishsilica-qt5 >= 0.10.26
BuildRequires: pkgconfig(sailfishapp) >= 1.0.2
BuildRequires: pkgconfig(Qt5Core) pkgconfig(Qt5DBus) pkgconfig(Qt5Quick)
BuildRequires: qt5-qtdeclarative-devel
BuildRequires: sailfishsilica-qt5-devel

%description
%{summary}.

Scans BLE advertisements via BlueZ for Find My (AirTag), Samsung SmartTag,
Tile and Chipolo beacons, and alerts when a tag that is separated from its
owner keeps appearing near you over time.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
make %{?_smp_mflags}

%install
rm -rf %{buildroot}
make INSTALL_ROOT=%{buildroot} install
install -D -m 644 systemd/harbour-trackerguard.service \
    %{buildroot}/usr/lib/systemd/user/harbour-trackerguard.service

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%dir %{_datadir}/%{name}
%{_datadir}/%{name}/qml
%{_datadir}/%{name}/translations
%{_datadir}/icons/*/harbour-trackerguard.png
/usr/lib/systemd/user/harbour-trackerguard.service
