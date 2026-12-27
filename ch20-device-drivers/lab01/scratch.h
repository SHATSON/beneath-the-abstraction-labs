/* scratch.h - the ioctl interface of the scratch driver, shared by the driver and user space */
#ifndef SCRATCH_H
#define SCRATCH_H
#include <linux/ioctl.h>

#define SCRATCH_MAGIC 'S'
#define SCRATCH_CLEAR     _IO(SCRATCH_MAGIC, 0)		/* zero the buffer and its length */
#define SCRATCH_GET_SIZE  _IOR(SCRATCH_MAGIC, 1, int)	/* bytes currently stored */
#define SCRATCH_FILL      _IOW(SCRATCH_MAGIC, 2, int)	/* fill the whole buffer with one byte */
#endif
