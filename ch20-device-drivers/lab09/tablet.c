/* tablet.c - a user-space driver for QEMU's USB tablet with libusb: find it, read its
 * descriptors, claim its interface and decode the reports from its interrupt endpoint. */
#include <libusb-1.0/libusb.h>
#include <stdio.h>
#include <stdlib.h>

#define VID 0x0627		/* QEMU's USB devices */
#define PID 0x0001

int main(int argc, char **argv)
{
	int reports = argc > 1 ? atoi(argv[1]) : 5;
	libusb_context *ctx;
	libusb_init_context(&ctx, NULL, 0);
	libusb_device_handle *h = libusb_open_device_with_vid_pid(ctx, VID, PID);
	if (!h) { fprintf(stderr, "no %04x:%04x device (are you root?)\n", VID, PID); return 1; }

	libusb_device *dev = libusb_get_device(h);
	struct libusb_device_descriptor dd;
	libusb_get_device_descriptor(dev, &dd);
	unsigned char s[128];
	libusb_get_string_descriptor_ascii(h, dd.iProduct, s, sizeof s);
	printf("bus %d device %d: %04x:%04x \"%s\", USB %x.%02x, class %d, %d configuration(s)\n",
	       libusb_get_bus_number(dev), libusb_get_device_address(dev), dd.idVendor, dd.idProduct, s,
	       dd.bcdUSB >> 8, dd.bcdUSB & 0xff, dd.bDeviceClass, dd.bNumConfigurations);

	struct libusb_config_descriptor *cfg;
	libusb_get_active_config_descriptor(dev, &cfg);
	const struct libusb_interface_descriptor *id = &cfg->interface[0].altsetting[0];
	const struct libusb_endpoint_descriptor *ep = &id->endpoint[0];
	printf("interface 0: class %d (HID), subclass %d, protocol %d, %d endpoint(s)\n",
	       id->bInterfaceClass, id->bInterfaceSubClass, id->bInterfaceProtocol, id->bNumEndpoints);
	printf("endpoint %#04x: %s, interrupt, %d-byte packets, polled every %d ms\n", ep->bEndpointAddress,
	       ep->bEndpointAddress & 0x80 ? "IN" : "OUT", ep->wMaxPacketSize, ep->bInterval);

	/* the HID report descriptor says what the reports mean; fetch it with a control transfer */
	unsigned char rd[256];
	int n = libusb_control_transfer(h, LIBUSB_ENDPOINT_IN | LIBUSB_RECIPIENT_INTERFACE,
					LIBUSB_REQUEST_GET_DESCRIPTOR, (0x22 << 8) | 0, 0, rd, sizeof rd, 1000);
	printf("HID report descriptor: %d bytes:", n);
	for (int i = 0; i < n && i < 24; i++) printf(" %02x", rd[i]);
	printf(" ...\n");

	if (libusb_kernel_driver_active(h, 0) == 1) {
		printf("a kernel driver is bound to interface 0: detaching it\n");
		libusb_detach_kernel_driver(h, 0);
	}
	if (libusb_claim_interface(h, 0)) { fprintf(stderr, "claim failed\n"); return 1; }

	for (int i = 0; i < reports; i++) {
		unsigned char r[8];
		int got = 0, err = libusb_interrupt_transfer(h, ep->bEndpointAddress, r, ep->wMaxPacketSize, &got, 5000);
		if (err) { printf("report %d: %s\n", i, libusb_error_name(err)); continue; }
		/* QEMU's tablet report: buttons, X (16-bit LE), Y (16-bit LE), wheel; X and Y are 0..32767 */
		printf("report %d (%d bytes): buttons %#x, x %5d, y %5d, wheel %d\n", i, got, r[0],
		       r[1] | r[2] << 8, r[3] | r[4] << 8, (signed char)r[5]);
	}
	libusb_release_interface(h, 0);
	libusb_close(h);
	libusb_exit(ctx);
	return 0;
}
