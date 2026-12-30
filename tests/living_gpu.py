"""Per-process PDH utilisation, sampled once a second. No process list or UI contents."""
import ctypes as C
from ctypes import wintypes as W
D,H,Ptr=W.DWORD,W.HANDLE,C.c_void_p

class Format(C.Structure):
    _fields_=[('status',D),('value',C.c_double)]
class Item(C.Structure):
    _fields_=[('name',W.LPWSTR),('data',Format)]

pdh=C.WinDLL('pdh')
def func(name,*args):
    f=getattr(pdh,"Pdh"+name)
    f.restype=D
    f.argtypes=args
    return f
start=func("OpenQueryW",W.LPCWSTR,C.c_size_t,C.POINTER(H))
add=func("AddEnglishCounterW",H,W.LPCWSTR,C.c_size_t,C.POINTER(H))
read=func("GetFormattedCounterArrayW",H,D,C.POINTER(D),C.POINTER(D),Ptr)
collect=func("CollectQueryData",H)
end=func("CloseQuery",H)

class Engine:
    def __init__(self,pid):
        self.q=H()
        self.counter=H()
        if not start(None,0,C.byref(self.q)):
            if not add(self.q,fr"\GPU Engine(pid_{pid}_*engtype_3D)\Utilization Percentage",0,C.byref(self.counter)):
                collect(self.q)
    def sample(self):
        if not self.counter or collect(self.q):return None
        n,size=D(),D()
        read(self.counter,0x200,C.byref(size),C.byref(n),None)
        if not size.value:return None
        buf=C.create_string_buffer(size.value)
        if read(self.counter,0x200,C.byref(size),C.byref(n),buf):return None
        items=C.cast(buf,C.POINTER(Item))
        values=[items[i].data.value for i in range(n.value) if items[i].data.status in (0,1)]
        return round(max(values),4) if values else None
    def close(self):
        if self.q:end(self.q);self.q=None