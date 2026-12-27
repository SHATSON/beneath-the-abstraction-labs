/* counterd.c - a small D-Bus service written with sd-bus.
 * Object /org/example/Counter, interface org.example.Counter:
 *   method  Add(i delta) -> (i value)      emits Changed(i value)
 *   method  Snapshot()   -> (h fd)         a file descriptor to a log file
 *   method  Quit()
 *   property Value (i, read-only, emits PropertiesChanged) */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <systemd/sd-bus.h>

static int value;
static int quit;

static int method_add(sd_bus_message *m, void *userdata, sd_bus_error *err)
{
	int delta;
	int r = sd_bus_message_read(m, "i", &delta);
	if (r < 0) return r;
	if (delta == 0)
		return sd_bus_error_set(err, "org.example.Counter.Error.Zero", "adding zero is pointless");
	value += delta;
	sd_bus *bus = sd_bus_message_get_bus(m);
	sd_bus_emit_signal(bus, "/org/example/Counter", "org.example.Counter", "Changed", "i", value);
	sd_bus_emit_properties_changed(bus, "/org/example/Counter", "org.example.Counter", "Value", NULL);
	printf("counterd: Add(%d) from %s -> %d\n", delta, sd_bus_message_get_sender(m), value);
	fflush(stdout);
	(void)userdata;
	return sd_bus_reply_method_return(m, "i", value);
}

static int method_snapshot(sd_bus_message *m, void *userdata, sd_bus_error *err)
{
	char line[64];
	int fd = open("/home/claude/ch22/lab10/snapshot.txt", O_RDWR | O_CREAT | O_TRUNC, 0600);
	if (fd < 0) return sd_bus_error_set_errno(err, errno);
	int n = snprintf(line, sizeof line, "value=%d written by pid %d\n", value, getpid());
	if (write(fd, line, n) != n) {}
	lseek(fd, 0, SEEK_SET);
	int r = sd_bus_reply_method_return(m, "h", fd);	/* sd-bus dups the fd into the message */
	close(fd);
	(void)userdata;
	return r;
}

static int method_quit(sd_bus_message *m, void *userdata, sd_bus_error *err)
{
	quit = 1;
	(void)userdata; (void)err;
	return sd_bus_reply_method_return(m, "");
}

static int get_value(sd_bus *bus, const char *path, const char *iface, const char *prop,
		     sd_bus_message *reply, void *userdata, sd_bus_error *err)
{
	(void)bus; (void)path; (void)iface; (void)prop; (void)userdata; (void)err;
	return sd_bus_message_append(reply, "i", value);
}

static const sd_bus_vtable vtable[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_METHOD_WITH_NAMES("Add", "i", SD_BUS_PARAM(delta), "i", SD_BUS_PARAM(value), method_add, 0),
	SD_BUS_METHOD_WITH_NAMES("Snapshot", "", , "h", SD_BUS_PARAM(fd), method_snapshot, 0),
	SD_BUS_METHOD("Quit", "", "", method_quit, 0),
	SD_BUS_PROPERTY("Value", "i", get_value, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
	SD_BUS_SIGNAL_WITH_NAMES("Changed", "i", SD_BUS_PARAM(value), 0),
	SD_BUS_VTABLE_END
};

int main(void)
{
	sd_bus *bus = NULL;
	sd_bus_slot *slot = NULL;
	int r = sd_bus_open_user(&bus);		/* honours DBUS_SESSION_BUS_ADDRESS */
	if (r < 0) { fprintf(stderr, "connect: %s\n", strerror(-r)); return 1; }
	r = sd_bus_add_object_vtable(bus, &slot, "/org/example/Counter", "org.example.Counter", vtable, NULL);
	if (r < 0) { fprintf(stderr, "vtable: %s\n", strerror(-r)); return 1; }
	r = sd_bus_request_name(bus, "org.example.Counter", 0);
	if (r < 0) { fprintf(stderr, "name: %s\n", strerror(-r)); return 1; }
	const char *unique;
	sd_bus_get_unique_name(bus, &unique);
	printf("counterd: pid %d, unique name %s, owns org.example.Counter\n", getpid(), unique);
	fflush(stdout);
	while (!quit) {
		r = sd_bus_process(bus, NULL);	/* handle one message, if any */
		if (r < 0) { fprintf(stderr, "process: %s\n", strerror(-r)); break; }
		if (r > 0) continue;
		r = sd_bus_wait(bus, UINT64_MAX);	/* poll() on the bus socket */
		if (r < 0) { fprintf(stderr, "wait: %s\n", strerror(-r)); break; }
	}
	sd_bus_flush(bus);
	sd_bus_slot_unref(slot);
	sd_bus_unref(bus);
	printf("counterd: exiting\n");
	return 0;
}
