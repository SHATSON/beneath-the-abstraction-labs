/* counter.c - a client for counterd: calls Add, reads the property, handles an error,
 * and receives a file descriptor from Snapshot. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <systemd/sd-bus.h>

#define DEST "org.example.Counter", "/org/example/Counter", "org.example.Counter"

int main(void)
{
	sd_bus *bus = NULL;
	sd_bus_error err = SD_BUS_ERROR_NULL;
	sd_bus_message *reply = NULL;
	if (sd_bus_open_user(&bus) < 0) return 1;

	for (int d = 1; d <= 3; d++) {
		int v;
		if (sd_bus_call_method(bus, DEST, "Add", &err, &reply, "i", d * 10) < 0) {
			fprintf(stderr, "Add: %s\n", err.message); return 1;
		}
		sd_bus_message_read(reply, "i", &v);
		printf("client: Add(%d) returned %d\n", d * 10, v);
		reply = sd_bus_message_unref(reply);
	}
	int prop;
	sd_bus_get_property_trivial(bus, DEST, "Value", &err, 'i', &prop);
	printf("client: property Value = %d\n", prop);

	int r = sd_bus_call_method(bus, DEST, "Add", &err, &reply, "i", 0);
	printf("client: Add(0) failed: r=%d, name %s, message \"%s\"\n", r, err.name, err.message);
	sd_bus_error_free(&err);

	if (sd_bus_call_method(bus, DEST, "Snapshot", &err, &reply, "") < 0) {
		fprintf(stderr, "Snapshot: %s\n", err.message); return 1;
	}
	int fd;
	sd_bus_message_read(reply, "h", &fd);		/* owned by the message */
	char buf[128] = "";
	ssize_t n = read(fd, buf, sizeof buf - 1);
	printf("client: Snapshot gave fd %d; read %zd bytes: %s", fd, n, buf);
	sd_bus_message_unref(reply);
	sd_bus_unref(bus);
	return 0;
}
