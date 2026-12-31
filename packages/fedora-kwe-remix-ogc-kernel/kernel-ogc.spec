%{!?ogc_version:%global ogc_version 7.3.9}
%{!?ogc_release:%global ogc_release ogc2.1.fc45}
%{!?ogc_stage:%global ogc_stage %{_builddir}/ogc-stage}
%{!?kwe_release:%global kwe_release 1}

# The kernel release (uname -r) stays exactly as built by OGC/Universal Blue.
# The RPM release gets a KWEEMIX suffix so remix updates can deliver the
# Universal Blue-signed rebuild over the old unsigned 45-10 packages.
%global kverstr %{ogc_version}-%{ogc_release}.%{_arch}
%global kwe_evr_release %{ogc_release}.kwe%{kwe_release}
%global evr %{ogc_version}-%{kwe_evr_release}
%global old_unsigned_evr %{ogc_version}-%{ogc_release}

# Fedora KWEEMIX repackaging of the Universal Blue-signed Open Gaming
# Collective kernel RPMs. The binaries and kernel-install scriptlets match
# OGC's upstream Fedora 45 build, but the package family is renamed so it
# never shares package names, install-only slots, or file ownership with
# Fedora's stock kernel.

Name:           kernel-ogc
Version:        %{ogc_version}
Release:        %{kwe_evr_release}
Summary:        Universal Blue-signed OGC gaming kernel for Fedora KWEEMIX
License:        GPLv2
URL:            https://github.com/OpenGamingCollective/kernel-packages
Source0:        SOURCE-OFFER.txt
ExclusiveArch:  x86_64
AutoReqProv:    no

Requires:       kernel-ogc-core = %{evr}
Requires:       kernel-ogc-modules = %{evr}
# Replace the old unsigned 45-10 repackaging of the same kernel release.
# Only that exact EVR is obsoleted so older OGC kernels remain installable
# alongside newer OGC releases.
Obsoletes:      kernel-ogc = %{old_unsigned_evr}

%description
The Linux kernel with Open Gaming Collective (OGC) patches, built by OGC and
signed for UEFI Secure Boot by Universal Blue, repackaged for Fedora KWEEMIX
under a separate kernel-ogc package family.

This package is the meta package. It installs the OGC kernel core and module
packages. Fedora's stock kernel packages remain separate and can be installed
at the same time.

%package core
Summary:        OGC kernel core
License:        GPLv2
Provides:       installonlypkg(kernel)
Provides:       kernel-ogc-uname-r = %{kverstr}
Provides:       kernel-ogc-core-uname-r = %{kverstr}
Requires:       kernel-ogc-modules = %{evr}
Requires:       /bin/sh
Requires:       /usr/bin/kernel-install
Requires:       bash
Requires:       coreutils
Requires:       dracut
Requires:       grubby
Requires:       linux-firmware
Obsoletes:      kernel-ogc-core = %{old_unsigned_evr}

%description core
The OGC kernel core package. It provides the kernel image, System.map,
config, symvers and the kernel-install/BLS integration. The module tree is
provided by kernel-ogc-modules.

%package modules
Summary:        OGC kernel modules
License:        GPLv2
Provides:       installonlypkg(kernel-module)
Provides:       kernel-ogc-modules-uname-r = %{kverstr}
Requires:       /bin/sh
Requires:       kmod
Obsoletes:      kernel-ogc-modules = %{old_unsigned_evr}

%description modules
Kernel modules matching the OGC kernel core package.

%package devel
Summary:        Development files for the OGC kernel
License:        GPLv2
AutoReqProv:    no
Provides:       installonlypkg(kernel)
Provides:       kernel-ogc-devel-uname-r = %{kverstr}
Requires:       /bin/sh
Requires:       bison
Requires:       elfutils-libelf-devel
Requires:       findutils
Requires:       flex
Requires:       gcc
Requires:       kernel-ogc-core = %{evr}
Requires:       make
Requires:       openssl-devel
Requires:       perl-interpreter
Obsoletes:      kernel-ogc-devel = %{old_unsigned_evr}

%description devel
Headers, Makefiles and build metadata for building out-of-tree modules
against the OGC kernel. Optional; not installed by the desktop ISO by default.

%prep
# The prebuilt OGC kernel files are extracted by scripts/build-ogc-rpms.sh into
# %{ogc_stage}. There is no source archive to unpack here.

%install
rm -rf %{buildroot}
mkdir -p %{buildroot}%{_datadir}/doc/%{name}
install -m 0644 %{SOURCE0} %{buildroot}%{_datadir}/doc/%{name}/SOURCE-OFFER.txt
cp -a %{ogc_stage}/. %{buildroot}/

%post core
if [ "`uname -i`" = "x86_64" -o "`uname -i`" = "i386" ] &&
   [ -f /etc/sysconfig/kernel ]; then
  /bin/sed -r -i -e 's/^DEFAULTKERNEL=kernel-smp$/DEFAULTKERNEL=kernel/' /etc/sysconfig/kernel || exit $?
fi

%posttrans core
/bin/kernel-install add %{kverstr} /lib/modules/%{kverstr}/vmlinuz || exit $?
if command -v grubby >/dev/null 2>&1; then
  grubby --set-default="/boot/vmlinuz-%{kverstr}" || :
fi

%preun core
/bin/kernel-install remove %{kverstr} /lib/modules/%{kverstr}/vmlinuz || exit $?
if [ -x /usr/sbin/weak-modules ]; then
  /usr/sbin/weak-modules --remove-kernel %{kverstr} || exit $?
fi

%post modules
/sbin/depmod -a %{kverstr} || :

%post devel
if [ -f /etc/sysconfig/kernel ]; then
  . /etc/sysconfig/kernel || exit $?
fi
if [ "$HARDLINK" != "no" -a -x /usr/bin/hardlink -a ! -e /run/ostree-booted ]; then
  (cd /usr/src/kernels/%{kverstr} &&
   /usr/bin/find . -type f | while read f; do
     hardlink -c /usr/src/kernels/*.fc45.*/$f $f 2>&1 >/dev/null
   done)
fi

%files
%{_datadir}/doc/%{name}/SOURCE-OFFER.txt

%files core
%ghost %attr(0600, root, root) /boot/vmlinuz-%{kverstr}
%ghost %attr(0600, root, root) /boot/System.map-%{kverstr}
%ghost %attr(0600, root, root) /boot/initramfs-%{kverstr}.img
%ghost %attr(0600, root, root) /boot/symvers-%{kverstr}.gz
%ghost %attr(0644, root, root) /boot/config-%{kverstr}
/boot/.vmlinuz-%{kverstr}.hmac
%dir /lib/modules/%{kverstr}/
/lib/modules/%{kverstr}/.vmlinuz.hmac
/lib/modules/%{kverstr}/config
/lib/modules/%{kverstr}/vmlinuz
/lib/modules/%{kverstr}/System.map
/lib/modules/%{kverstr}/symvers.gz

%files modules
/lib/modules/%{kverstr}/
%exclude /lib/modules/%{kverstr}/.vmlinuz.hmac
%exclude /lib/modules/%{kverstr}/config
%exclude /lib/modules/%{kverstr}/vmlinuz
%exclude /lib/modules/%{kverstr}/System.map
%exclude /lib/modules/%{kverstr}/symvers.gz
%exclude /lib/modules/%{kverstr}/build
%exclude /lib/modules/%{kverstr}/source

%files devel
%defattr(-, root, root)
/usr/src/kernels/%{kverstr}
/lib/modules/%{kverstr}/build
/lib/modules/%{kverstr}/source

%changelog
* Thu Dec 31 2026 Fedora KWEEMIX <noreply@example.invalid> - 7.3.9-ogc2.1.fc45.kwe1
- Repackage the Universal Blue-signed OGC Fedora 45 kernel binaries as kernel-ogc
- Replace the old unsigned 45-10 kernel-ogc EVR for the same kernel release

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 7.3.9-ogc2.1.fc45
- Repackage OGC Fedora 45 kernel binaries as the kernel-ogc family
