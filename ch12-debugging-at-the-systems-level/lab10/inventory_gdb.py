# inventory_gdb.py - teach GDB about this program's data structures.
import gdb

class ItemListPrinter:
    """Print a struct item * as the whole list it heads."""
    def __init__(self, val):
        self.val = val
    def to_string(self):
        parts, p, n = [], self.val, 0
        while int(p) != 0 and n < 100:              # stop on NULL, or on a loop
            parts.append(f'{p["name"].string()}={int(p["quantity"])}')
            p, n = p["next"], n + 1
        return "inventory[" + ", ".join(parts) + "]"

def lookup(val):
    t = val.type.strip_typedefs()
    if t.code == gdb.TYPE_CODE_PTR and str(t.target().strip_typedefs()) == "struct item":
        return ItemListPrinter(val)
    return None

gdb.pretty_printers.append(lookup)

class ListLength(gdb.Function):
    """$list_len(ptr): number of nodes in a linked list with a 'next' field."""
    def __init__(self):
        super().__init__("list_len")
    def invoke(self, p):
        n = 0
        while int(p) != 0:
            n, p = n + 1, p["next"]
        return n

ListLength()
