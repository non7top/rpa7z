// Pickle.h
//
// A deliberately tiny, safe subset-decoder for Python's pickle format
// (protocols 0-5), just large enough to read the value shape Ren'Py's RPA
// archives use for their index: a dict mapping filenames (str, or bytes in
// archives written by Python 2 era Ren'Py) to a one-element list holding an
// (offset, length, prefix) tuple.
//
// This is NOT a general pickle implementation. Opcodes that pickle.loads()
// would use to construct or call arbitrary Python objects (BUILD, INST,
// NEWOBJ, ...) are simply not recognized -- with one narrow, hardcoded
// exception: GLOBAL + REDUCE is allowed *only* for the exact combination
// `__builtin__.bytes()` / `builtins.bytes()` called with zero arguments,
// which always and only produces an empty bytes object. That specific,
// side-effect-free, argument-free construction is how Python 3's pickler
// is forced to represent `b""` at protocol < 3 (bytes has no native
// opcode before protocol 3), and real .rpa files hit this in practice
// whenever they're built or repacked by a Python-3-run copy of a tool
// that pins protocol 2 (e.g. rpatool), even though Ren'Py's own archiver
// always writes the RPA index's `b""` prefix field this way. Anything
// else passed to GLOBAL or REDUCE -- any other module/name, any non-empty
// argument tuple -- is rejected, so this still can't be used to construct
// or call anything else. Otherwise the decoder can only ever build the
// primitive tree of {Int, Bytes, Str, Tuple, List, Dict} below, so a
// maliciously crafted .rpa cannot use it to execute code the way it could
// with real Python pickle.loads().
//
// Deliberately unsupported: pickle protocol 0's text-based opcodes (INT,
// LONG, STRING, UNICODE, PUT/GET). No Python version Ren'Py has ever run
// on defaults to protocol 0 (Python 2.3, from 2003, already defaults to
// 2), so this only ever matters for a hand-crafted low-protocol pickle,
// not a real RPA archive. Protocols 1-5 (binary opcodes) are supported.
//
// No dependency on Windows/COM -- portable, unit-testable on any platform.

#ifndef RPA7Z_PICKLE_H
#define RPA7Z_PICKLE_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pickle {

enum class Type { Int, Bytes, Str, Tuple, List, Dict, Callable };

struct Value;
using ValuePtr = std::shared_ptr<Value>;

struct Value {
    Type type;

    int64_t intVal = 0;
    std::string bytesVal;                              // Bytes, Str, or Callable-name payload
    std::vector<ValuePtr> items;                        // Tuple or List
    std::vector<std::pair<ValuePtr, ValuePtr>> dictItems; // Dict, insertion order preserved

    explicit Value(Type t) : type(t) {}

    static ValuePtr MakeInt(int64_t v);
    static ValuePtr MakeBytes(std::string v);
    static ValuePtr MakeStr(std::string v);
    static ValuePtr MakeTuple(std::vector<ValuePtr> v);
    static ValuePtr MakeList(std::vector<ValuePtr> v);
    static ValuePtr MakeDict();
    static ValuePtr MakeCallable(std::string name); // only ever "bytes" -- see GLOBAL/REDUCE handling
};

class DecodeError : public std::runtime_error {
public:
    explicit DecodeError(const std::string &msg) : std::runtime_error(msg) {}
};

// Decodes a full pickle stream and returns its single top-level value
// (the object passed to pickle.dumps()). Throws DecodeError on any opcode
// outside the supported subset, or on malformed/truncated input.
ValuePtr Decode(const uint8_t *data, size_t size);

} // namespace pickle

#endif // RPA7Z_PICKLE_H
