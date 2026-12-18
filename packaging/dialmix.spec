Name:           dialmix
Version:        4.2
Release:        1%{?dist}
Summary:        Per-application audio control for desktop and terminal
License:        MIT
Source0:        DialMix-4.2-Linux-x86_64.tar.gz
ExclusiveArch:  x86_64
Requires:       python3 >= 3.10
Requires:       python3-qt5
Requires:       qt5-qttranslations
Requires:       (pulseaudio-utils or (pipewire-utils and wireplumber))
Recommends:     python3-gobject
Recommends:     qt5-qtwayland
Recommends:     xprop
%global debug_package %{nil}
%global _build_id_links none

%description
Controls playback streams through PulseAudio or PipeWire using Qt or a terminal.

%prep
%setup -q -n DialMix-4.2

%build

%install
install -d %{buildroot}/usr/lib/dialmix/icons %{buildroot}%{_bindir}
install -m 0644 LICENSE THIRD_PARTY_NOTICES.md i18n.py audio.py cli.py core.py desktop.py gui.py ui.py libdialmix.so *.css dialmix.desktop dialmix.png %{buildroot}/usr/lib/dialmix/
install -d %{buildroot}/usr/lib/dialmix/LICENSES
install -m 0644 LICENSES/*.txt %{buildroot}/usr/lib/dialmix/LICENSES/
install -d %{buildroot}/usr/lib/dialmix/locales
install -m 0644 locales/*.json %{buildroot}/usr/lib/dialmix/locales/
install -m 0644 icons/*.svg %{buildroot}/usr/lib/dialmix/icons/
install -m 0755 dialmix dialmix-gui %{buildroot}/usr/lib/dialmix/
for f in dialmix dialmix-gui; do ln -s ../lib/dialmix/$f %{buildroot}%{_bindir}/$f; done
install -Dm0644 dialmix.desktop %{buildroot}%{_datadir}/applications/dialmix.desktop
install -Dm0644 dialmix.png %{buildroot}%{_datadir}/icons/hicolor/256x256/apps/dialmix.png

%files
%license LICENSE
%doc THIRD_PARTY_NOTICES.md
/usr/lib/dialmix
%{_bindir}/dialmix
%{_bindir}/dialmix-gui
%{_datadir}/applications/dialmix.desktop
%{_datadir}/icons/hicolor/256x256/apps/dialmix.png
