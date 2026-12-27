/* a.c - refers to a function and a variable defined in b.c */
extern int shared;
int add_shared(int x);

int use(void)
{
    shared = 5;
    return add_shared(37);
}
