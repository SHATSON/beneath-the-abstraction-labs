# boot.cmd - U-Boot script; mkimage wraps it as boot.scr, which U-Boot's standard boot finds
echo "boot.scr: loading kernel, device tree and initramfs from ${devtype} ${devnum}:${distro_bootpart}"
load ${devtype} ${devnum}:${distro_bootpart} ${kernel_addr_r} Image
load ${devtype} ${devnum}:${distro_bootpart} ${fdt_addr} lab.dtb
fdt addr ${fdt_addr}
fdt print /chosen
load ${devtype} ${devnum}:${distro_bootpart} ${ramdisk_addr_r} initramfs.cpio.gz
setenv bootargs "console=ttyAMA0 earlycon lab=uboot"
booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr}
