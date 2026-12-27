/* maps.c: how many guarded allocations fit under vm.max_map_count? */
#include <stdio.h>
#include <stdlib.h>
int main(void)
{
	long n = 0;
	while (malloc(16)) n++;
	printf("%ld allocations of 16 bytes before malloc returned NULL\n", n);
	return 0;
}
