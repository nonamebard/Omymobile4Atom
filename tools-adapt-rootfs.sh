#!/bin/bash
set -u
B=/home/imine/omamobile-atom-port/build; IMG=$B/omamobile-rootfs.img; R=/mnt/omamobile-root
cd $B
if [ -f omamobile-rootfs.dl ]; then
  if file omamobile-rootfs.dl | grep -qi 'android sparse'; then simg2img omamobile-rootfs.dl $IMG && rm omamobile-rootfs.dl; else mv omamobile-rootfs.dl $IMG; fi
fi
file $IMG; sudo e2fsck -fy $IMG | tail -3
sudo mkdir -p $R
cleanup(){ sync; sudo umount -R $R 2>/dev/null; }
trap cleanup EXIT
sudo mount -o loop $IMG $R || exit 1
echo "== os-release"; cat $R/etc/os-release | head -3
echo "== users"; grep -vE 'nologin|/bin/false' $R/etc/passwd
echo "== shadow root"; sudo grep '^root' $R/etc/shadow | cut -c1-20
echo "== fstab"; cat $R/etc/fstab
echo "== enabled units"; find $R/etc/systemd/system -name '*.wants' -type d | while read d; do echo "$(basename $d): $(ls $d|tr '\n' ' ')"; done
echo "== omamobile units"; ls $R/usr/lib/systemd/system $R/etc/systemd/system | grep -iE 'omamobile|cheetah|aoc|pixel|gs201|modem|bootctl|waves|google|greetd|getty|first|ssh|NetworkManager|iwd' | sort -u
echo "== greetd"; cat $R/etc/greetd/config.toml 2>/dev/null
echo "== hypr launch"; ls $R/usr/share/omamobile 2>/dev/null | head -30; grep -rlE 'Hyprland|start-hyprland' $R/usr/bin $R/usr/lib/omamobile $R/usr/share/omamobile 2>/dev/null | head
echo "== hypr configs"; ls -d $R/home/*/.config/hypr $R/etc/xdg/hypr $R/usr/share/omamobile/hypr* 2>/dev/null
echo "== pacman"; grep -n Sandbox $R/etc/pacman.conf
# --- adapt
sudo mkdir -p $R/etc/systemd/network $R/etc/systemd/system.conf.d $R/etc/ssh/sshd_config.d $R/etc/environment.d $R/etc/systemd/system/multi-user.target.wants
printf '[Match]\nName=usb0\n\n[Network]\nKeepConfiguration=yes\n' | sudo tee $R/etc/systemd/network/10-usb0.network >/dev/null
if [ -d $R/etc/NetworkManager ]; then sudo mkdir -p $R/etc/NetworkManager/conf.d; printf '[keyfile]\nunmanaged-devices=interface-name:usb0\n' | sudo tee $R/etc/NetworkManager/conf.d/10-unmanage-usb0.conf >/dev/null; echo NM-unmanage-added; fi
printf '[Manager]\nRuntimeWatchdogSec=15s\nShutdownWatchdogSec=2min\n' | sudo tee $R/etc/systemd/system.conf.d/10-watchdog.conf >/dev/null
printf 'PermitRootLogin yes\nPasswordAuthentication yes\n' | sudo tee $R/etc/ssh/sshd_config.d/99-atom-usb.conf >/dev/null
[ -f $R/usr/lib/systemd/system/sshd.service ] && sudo ln -sf /usr/lib/systemd/system/sshd.service $R/etc/systemd/system/multi-user.target.wants/sshd.service && echo sshd-enabled || echo NO-SSHD-PACKAGE
H=$(openssl passwd -6 omarchy); sudo sed -i "s|^root:[^:]*:|root:$H:|" $R/etc/shadow && echo root-pw-set
printf 'LIBGL_ALWAYS_SOFTWARE=1\nWLR_RENDERER=pixman\nWLR_DRM_NO_ATOMIC=1\nAQ_NO_MODIFIERS=1\nAQ_FORCE_LINEAR_BLIT=0\n' | sudo tee $R/etc/environment.d/90-atom-simpledrm.conf >/dev/null
sudo tee $R/etc/atom-hyprland.conf >/dev/null <<'EOF'
# Unihertz Atom simpledrm overrides (sourced last from user hyprland.conf)
env = LIBGL_ALWAYS_SOFTWARE,1
env = WLR_RENDERER,pixman
env = WLR_DRM_NO_ATOMIC,1
env = AQ_NO_MODIFIERS,1
env = AQ_FORCE_LINEAR_BLIT,0
monitor = ,240x432@60,0x0,1
input {
  touchdevice {
    enabled = true
    output = Unknown-1
  }
}
EOF
for f in $R/home/*/.config/hypr/hyprland.conf $R/etc/skel/.config/hypr/hyprland.conf; do [ -f "$f" ] && ! grep -q atom-hyprland "$f" && echo 'source = /etc/atom-hyprland.conf' | sudo tee -a "$f" >/dev/null && echo "hypr-sourced: $f"; done
grep -q '^DisableSandbox' $R/etc/pacman.conf || sudo sed -i '/^\[options\]/a DisableSandbox' $R/etc/pacman.conf
sudo cp $R/etc/fstab $R/etc/fstab.omamobile-orig
sudo awk '/^[[:space:]]*#/||NF==0{print;next} $2=="/"{$4="defaults,noatime";print;next} {print "#atom# "$0}' $R/etc/fstab.omamobile-orig | sudo tee $R/etc/fstab >/dev/null
echo "== masking"
for u in $(ls $R/usr/lib/systemd/system $R/etc/systemd/system 2>/dev/null | grep -iE 'cheetah|aoc|pixel|gs201|gs101|zuma|modem|bootctl|waves|google|tensor|omamobile-boot|rmtfs|qrtr|ufs' | grep -E '\.(service|timer|path|socket|mount)$' | sort -u); do sudo ln -sf /dev/null $R/etc/systemd/system/$u; echo masked $u; done
echo "== fstab now"; cat $R/etc/fstab
df -h $R | tail -1
