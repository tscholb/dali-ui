Name:           com.samsung.dali.netflix-tv
Summary:        DALi UI TV sample for offline device testing
Version:        1.0.0
Release:        1
Group:          Applications/Multimedia
License:        Apache-2.0 AND LicenseRef-Private-Media
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  pkgconfig
BuildRequires:  pkgconfig(dali3-core)
BuildRequires:  pkgconfig(dali3-adaptor)
BuildRequires:  dali3-integration-devel
BuildRequires:  dali3-adaptor-integration-devel
BuildRequires:  pkgconfig(dali3-ui-foundation)
BuildRequires:  pkgconfig(dali3-ui-components)
BuildRequires:  pkgconfig(capi-media-player)
BuildRequires:  coregl
Requires:       dali3-extension-video-player-plugin

%description
Standalone DALi TV UI with locally prepared media. Private test build.
Media retains its original rights. Do not publish this package or source archive.

%define app_root_dir samples/tv-demo/netflix-tv
%define app_ro_dir   %{_prefix}/apps/%{name}
%define xml_file_dir %{_datadir}/packages

%prep
%setup -q
test -f private-media/SHA256SUMS || { echo "Use netflix-tv/gbs-build.sh to stage the media first"; exit 1; }
expected=61
if test -f private-media/samples/art.tsv; then
  expected=842
  test "$(grep -c '  tv-wide/.*-wide\.webp$' private-media/SHA256SUMS)" = 204
fi
if test -d private-media/astc; then
  test "$expected" = 842
  test "$(grep -c '  astc/tv-wide/.*-wide\.astc$' private-media/SHA256SUMS)" = 204
  textures=614
  if grep -q '  astc/[0-9].*-wide\.astc$' private-media/SHA256SUMS; then textures=818; fi
  test "$(grep -c '  astc/.*\.astc$' private-media/SHA256SUMS)" = "$textures"
  expected=$((expected + textures))
fi
test "$(wc -l < private-media/SHA256SUMS)" = "$expected"
(cd private-media && sha256sum -c SHA256SUMS)

%build
export CFLAGS="$CFLAGS -fno-use-linker-plugin"
export CXXFLAGS="$CXXFLAGS -fno-use-linker-plugin"
cmake -S %{app_root_dir} -B netflix-build \
      -DCMAKE_INSTALL_PREFIX=%{app_ro_dir} -DCMAKE_BUILD_TYPE=Release \
      -DTIZEN=ON -DNETFLIX_TV_BUNDLED_MEDIA=ON
cmake --build netflix-build %{?jobs:--parallel %jobs}

%install
DESTDIR=%{buildroot} cmake --install netflix-build
install -Dm644 %{app_root_dir}/%{name}.xml %{buildroot}%{xml_file_dir}/%{name}.xml
dest=%{buildroot}%{app_ro_dir}/res/netflix
install -d "$dest"
sums="$PWD/private-media/SHA256SUMS"
while read -r digest filename; do
    install -Dm644 "private-media/$filename" "$dest/$filename"
done < "$sums"
(cd "$dest" && sha256sum -c "$sums")

%files
%manifest %{app_root_dir}/%{name}.manifest
%defattr(-,root,root,-)
%{app_ro_dir}/bin/netflix-tv.example
%{app_ro_dir}/res
%{xml_file_dir}/%{name}.xml
