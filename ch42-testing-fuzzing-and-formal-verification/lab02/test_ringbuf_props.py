# test_ringbuf_props.py - property-based, stateful tests of the C ring buffer against a Python model (Lab 2).
# Hypothesis generates random sequences of push/pop/peek calls, runs them on the C code and on
# collections.deque, and checks that both agree after every step.
import ctypes, collections
from hypothesis import settings, strategies as st
from hypothesis.stateful import RuleBasedStateMachine, rule, invariant, initialize

lib = ctypes.CDLL("./libringbuf.so")
class RB(ctypes.Structure):
    _fields_ = [("data", ctypes.POINTER(ctypes.c_int)), ("cap", ctypes.c_size_t),
                ("head", ctypes.c_size_t), ("len", ctypes.c_size_t)]

class RingBufferMachine(RuleBasedStateMachine):
    @initialize(cap=st.integers(min_value=0, max_value=8))
    def start(self, cap):
        self.rb, self.model, self.next = RB(), collections.deque(), 1000
        assert lib.rb_init(ctypes.byref(self.rb), ctypes.c_size_t(cap)) == 0

    @rule()
    def push(self):                      # distinct, non-zero values: stale memory can never look right
        v, self.next = self.next, self.next + 1
        assert lib.rb_push(ctypes.byref(self.rb), v) == 0
        self.model.append(v)

    @rule()
    def pop(self):
        out = ctypes.c_int()
        rc = lib.rb_pop(ctypes.byref(self.rb), ctypes.byref(out))
        if self.model:
            assert rc == 0 and out.value == self.model.popleft()
        else:
            assert rc == -1

    @invariant()
    def same_contents(self):
        out, got = ctypes.c_int(), []
        for i in range(lib.rb_len(ctypes.byref(self.rb))):
            assert lib.rb_peek(ctypes.byref(self.rb), ctypes.c_size_t(i), ctypes.byref(out)) == 0
            got.append(out.value)
        assert got == list(self.model)

    def teardown(self):
        lib.rb_free(ctypes.byref(self.rb))

RingBufferMachine.TestCase.settings = settings(max_examples=500, stateful_step_count=30, deadline=None)
TestRingBuffer = RingBufferMachine.TestCase
