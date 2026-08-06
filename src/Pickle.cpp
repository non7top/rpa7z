// Pickle.cpp -- see Pickle.h for scope/rationale.

#include "Pickle.h"

#include <cstring>

namespace pickle {

ValuePtr Value::MakeInt(int64_t v) {
    auto p = std::make_shared<Value>(Type::Int);
    p->intVal = v;
    return p;
}

ValuePtr Value::MakeBytes(std::string v) {
    auto p = std::make_shared<Value>(Type::Bytes);
    p->bytesVal = std::move(v);
    return p;
}

ValuePtr Value::MakeStr(std::string v) {
    auto p = std::make_shared<Value>(Type::Str);
    p->bytesVal = std::move(v);
    return p;
}

ValuePtr Value::MakeTuple(std::vector<ValuePtr> v) {
    auto p = std::make_shared<Value>(Type::Tuple);
    p->items = std::move(v);
    return p;
}

ValuePtr Value::MakeList(std::vector<ValuePtr> v) {
    auto p = std::make_shared<Value>(Type::List);
    p->items = std::move(v);
    return p;
}

ValuePtr Value::MakeDict() {
    return std::make_shared<Value>(Type::Dict);
}

ValuePtr Value::MakeCallable(std::string name) {
    auto p = std::make_shared<Value>(Type::Callable);
    p->bytesVal = std::move(name);
    return p;
}

namespace {

// Opcode bytes, from CPython's Lib/pickle.py.
enum : uint8_t {
    OP_MARK = '(',
    OP_STOP = '.',
    OP_EMPTY_DICT = '}',
    OP_EMPTY_LIST = ']',
    OP_EMPTY_TUPLE = ')',
    OP_BININT = 'J',
    OP_BININT1 = 'K',
    OP_BININT2 = 'M',
    OP_BINSTRING = 'T',
    OP_SHORT_BINSTRING = 'U',
    OP_BINUNICODE = 'X',
    OP_APPEND = 'a',
    OP_DICT = 'd',
    OP_APPENDS = 'e',
    OP_BINGET = 'h',
    OP_LONG_BINGET = 'j',
    OP_LIST = 'l',
    OP_PUT = 'p',
    OP_BINPUT = 'q',
    OP_LONG_BINPUT = 'r',
    OP_SETITEM = 's',
    OP_TUPLE = 't',
    OP_SETITEMS = 'u',
    OP_GET = 'g',
    OP_BINBYTES = 'B',
    OP_SHORT_BINBYTES = 'C',
    OP_GLOBAL = 'c',
    OP_REDUCE = 'R',
    OP_PROTO = 0x80,
    OP_TUPLE1 = 0x85,
    OP_TUPLE2 = 0x86,
    OP_TUPLE3 = 0x87,
    OP_LONG1 = 0x8a,
    OP_LONG4 = 0x8b,
    OP_SHORT_BINUNICODE = 0x8c,
    OP_BINUNICODE8 = 0x8d,
    OP_BINBYTES8 = 0x8e,
    OP_MEMOIZE = 0x94,
    OP_FRAME = 0x95,
};

class Reader {
public:
    Reader(const uint8_t *data, size_t size) : m_data(data), m_size(size) {}

    uint8_t U8() {
        Need(1);
        return m_data[m_pos++];
    }

    uint16_t U16LE() {
        Need(2);
        uint16_t v = static_cast<uint16_t>(m_data[m_pos]) | (static_cast<uint16_t>(m_data[m_pos + 1]) << 8);
        m_pos += 2;
        return v;
    }

    uint32_t U32LE() {
        Need(4);
        uint32_t v = static_cast<uint32_t>(m_data[m_pos])
            | (static_cast<uint32_t>(m_data[m_pos + 1]) << 8)
            | (static_cast<uint32_t>(m_data[m_pos + 2]) << 16)
            | (static_cast<uint32_t>(m_data[m_pos + 3]) << 24);
        m_pos += 4;
        return v;
    }

    uint64_t U64LE() {
        uint64_t lo = U32LE();
        uint64_t hi = U32LE();
        return lo | (hi << 32);
    }

    int32_t S32LE() { return static_cast<int32_t>(U32LE()); }

    std::string Raw(size_t n) {
        Need(n);
        std::string s(reinterpret_cast<const char *>(m_data + m_pos), n);
        m_pos += n;
        return s;
    }

    // Decodes a little-endian two's-complement integer of `n` bytes
    // (pickle's LONG1/LONG4 encoding), as produced by CPython's
    // pickle.encode_long().
    int64_t SignedLE(size_t n) {
        Need(n);
        if (n == 0)
            return 0;
        if (n > 8)
            throw DecodeError("pickle: integer wider than 64 bits is not supported");
        uint64_t v = 0;
        for (size_t i = 0; i < n; i++)
            v |= static_cast<uint64_t>(m_data[m_pos + i]) << (8 * i);
        m_pos += n;
        // Sign-extend from n*8 bits to 64 bits.
        const unsigned bits = static_cast<unsigned>(n * 8);
        if (bits < 64 && (v & (uint64_t(1) << (bits - 1))))
            v |= ~uint64_t(0) << bits;
        return static_cast<int64_t>(v);
    }

    // Text line up to and including '\n', without the terminator -- used by
    // the old text-based PUT/GET opcodes.
    std::string Line() {
        size_t start = m_pos;
        while (m_pos < m_size && m_data[m_pos] != '\n')
            m_pos++;
        if (m_pos >= m_size)
            throw DecodeError("pickle: unterminated text line");
        std::string s(reinterpret_cast<const char *>(m_data + start), m_pos - start);
        m_pos++; // consume '\n'
        return s;
    }

    bool AtEnd() const { return m_pos >= m_size; }

private:
    void Need(size_t n) const {
        if (m_pos + n > m_size || m_pos + n < m_pos)
            throw DecodeError("pickle: truncated input");
    }

    const uint8_t *m_data;
    size_t m_size;
    size_t m_pos = 0;
};

size_t ParseDecimal(const std::string &s) {
    if (s.empty())
        throw DecodeError("pickle: empty decimal index");
    size_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9')
            throw DecodeError("pickle: malformed decimal index");
        v = v * 10 + static_cast<size_t>(c - '0');
    }
    return v;
}

} // namespace

ValuePtr Decode(const uint8_t *data, size_t size) {
    Reader r(data, size);
    std::vector<ValuePtr> stack;
    std::vector<size_t> marks;
    std::vector<ValuePtr> memo;

    auto pop = [&]() -> ValuePtr {
        if (stack.empty())
            throw DecodeError("pickle: stack underflow");
        ValuePtr v = stack.back();
        stack.pop_back();
        return v;
    };
    auto popMarked = [&]() -> std::vector<ValuePtr> {
        if (marks.empty())
            throw DecodeError("pickle: MARK stack underflow");
        size_t start = marks.back();
        marks.pop_back();
        if (start > stack.size())
            throw DecodeError("pickle: corrupt MARK");
        std::vector<ValuePtr> out(stack.begin() + static_cast<ptrdiff_t>(start), stack.end());
        stack.resize(start);
        return out;
    };
    auto memoPut = [&](size_t index, const ValuePtr &v) {
        if (index >= memo.size())
            memo.resize(index + 1);
        memo[index] = v;
    };
    auto memoGet = [&](size_t index) -> ValuePtr {
        if (index >= memo.size() || !memo[index])
            throw DecodeError("pickle: GET of undefined memo slot");
        return memo[index];
    };
    auto requireDict = [&](const ValuePtr &v) -> ValuePtr {
        if (!v || v->type != Type::Dict)
            throw DecodeError("pickle: SETITEM(S) target is not a dict");
        return v;
    };
    auto requireList = [&](const ValuePtr &v) -> ValuePtr {
        if (!v || v->type != Type::List)
            throw DecodeError("pickle: APPEND(S) target is not a list");
        return v;
    };

    for (;;) {
        if (r.AtEnd())
            throw DecodeError("pickle: missing STOP opcode");
        uint8_t op = r.U8();
        switch (op) {
            case OP_PROTO:
                r.U8(); // protocol version byte, unused
                break;
            case OP_FRAME:
                r.U64LE(); // frame length hint, unused: we hold the whole buffer already
                break;
            case OP_STOP:
                return pop();
            case OP_MARK:
                marks.push_back(stack.size());
                break;
            case OP_EMPTY_DICT:
                stack.push_back(Value::MakeDict());
                break;
            case OP_EMPTY_LIST:
                stack.push_back(Value::MakeList({}));
                break;
            case OP_EMPTY_TUPLE:
                stack.push_back(Value::MakeTuple({}));
                break;
            case OP_BININT:
                stack.push_back(Value::MakeInt(r.S32LE()));
                break;
            case OP_BININT1:
                stack.push_back(Value::MakeInt(r.U8()));
                break;
            case OP_BININT2:
                stack.push_back(Value::MakeInt(r.U16LE()));
                break;
            case OP_LONG1: {
                size_t n = r.U8();
                stack.push_back(Value::MakeInt(r.SignedLE(n)));
                break;
            }
            case OP_LONG4: {
                int32_t n = r.S32LE();
                if (n < 0)
                    throw DecodeError("pickle: negative LONG4 length");
                stack.push_back(Value::MakeInt(r.SignedLE(static_cast<size_t>(n))));
                break;
            }
            case OP_SHORT_BINSTRING:
                stack.push_back(Value::MakeBytes(r.Raw(r.U8())));
                break;
            case OP_BINSTRING: {
                int32_t n = r.S32LE();
                if (n < 0)
                    throw DecodeError("pickle: negative BINSTRING length");
                stack.push_back(Value::MakeBytes(r.Raw(static_cast<size_t>(n))));
                break;
            }
            case OP_SHORT_BINBYTES:
                stack.push_back(Value::MakeBytes(r.Raw(r.U8())));
                break;
            case OP_BINBYTES:
                stack.push_back(Value::MakeBytes(r.Raw(r.U32LE())));
                break;
            case OP_BINBYTES8:
                stack.push_back(Value::MakeBytes(r.Raw(r.U64LE())));
                break;
            case OP_GLOBAL: {
                std::string module = r.Line();
                std::string name = r.Line();
                if ((module == "__builtin__" || module == "builtins") && name == "bytes")
                    stack.push_back(Value::MakeCallable("bytes"));
                else
                    throw DecodeError(
                        "pickle: unsupported GLOBAL " + module + "." + name +
                        " (this decoder only allowlists __builtin__.bytes/builtins.bytes, "
                        "used by Python 3 to represent b\"\" at protocol < 3)");
                break;
            }
            case OP_REDUCE: {
                auto args = pop();
                auto callable = pop();
                if (callable && callable->type == Type::Callable && callable->bytesVal == "bytes" &&
                    args && args->type == Type::Tuple && args->items.empty()) {
                    stack.push_back(Value::MakeBytes(std::string()));
                } else {
                    throw DecodeError(
                        "pickle: unsupported REDUCE (this decoder only allows the argument-free "
                        "bytes() call that Python 3 uses to represent b\"\" at protocol < 3)");
                }
                break;
            }
            case OP_SHORT_BINUNICODE:
                stack.push_back(Value::MakeStr(r.Raw(r.U8())));
                break;
            case OP_BINUNICODE:
                stack.push_back(Value::MakeStr(r.Raw(r.U32LE())));
                break;
            case OP_BINUNICODE8:
                stack.push_back(Value::MakeStr(r.Raw(r.U64LE())));
                break;
            case OP_TUPLE1: {
                auto a = pop();
                stack.push_back(Value::MakeTuple({a}));
                break;
            }
            case OP_TUPLE2: {
                auto b = pop();
                auto a = pop();
                stack.push_back(Value::MakeTuple({a, b}));
                break;
            }
            case OP_TUPLE3: {
                auto c = pop();
                auto b = pop();
                auto a = pop();
                stack.push_back(Value::MakeTuple({a, b, c}));
                break;
            }
            case OP_TUPLE:
                stack.push_back(Value::MakeTuple(popMarked()));
                break;
            case OP_LIST:
                stack.push_back(Value::MakeList(popMarked()));
                break;
            case OP_DICT: {
                auto items = popMarked();
                if (items.size() % 2 != 0)
                    throw DecodeError("pickle: DICT with odd item count");
                auto d = Value::MakeDict();
                for (size_t i = 0; i < items.size(); i += 2)
                    d->dictItems.emplace_back(items[i], items[i + 1]);
                stack.push_back(d);
                break;
            }
            case OP_APPEND: {
                auto v = pop();
                auto list = requireList(pop());
                list->items.push_back(v);
                stack.push_back(list);
                break;
            }
            case OP_APPENDS: {
                auto items = popMarked();
                auto list = requireList(pop());
                for (auto &v : items)
                    list->items.push_back(v);
                stack.push_back(list);
                break;
            }
            case OP_SETITEM: {
                auto v = pop();
                auto k = pop();
                auto d = requireDict(pop());
                d->dictItems.emplace_back(k, v);
                stack.push_back(d);
                break;
            }
            case OP_SETITEMS: {
                auto items = popMarked();
                if (items.size() % 2 != 0)
                    throw DecodeError("pickle: SETITEMS with odd item count");
                auto d = requireDict(pop());
                for (size_t i = 0; i < items.size(); i += 2)
                    d->dictItems.emplace_back(items[i], items[i + 1]);
                stack.push_back(d);
                break;
            }
            case OP_MEMOIZE:
                if (stack.empty())
                    throw DecodeError("pickle: MEMOIZE with empty stack");
                memo.push_back(stack.back());
                break;
            case OP_BINPUT: {
                uint8_t idx = r.U8();
                if (stack.empty())
                    throw DecodeError("pickle: BINPUT with empty stack");
                memoPut(idx, stack.back());
                break;
            }
            case OP_LONG_BINPUT:
                if (stack.empty())
                    throw DecodeError("pickle: LONG_BINPUT with empty stack");
                memoPut(r.U32LE(), stack.back());
                break;
            case OP_PUT:
                if (stack.empty())
                    throw DecodeError("pickle: PUT with empty stack");
                memoPut(ParseDecimal(r.Line()), stack.back());
                break;
            case OP_BINGET:
                stack.push_back(memoGet(r.U8()));
                break;
            case OP_LONG_BINGET:
                stack.push_back(memoGet(r.U32LE()));
                break;
            case OP_GET:
                stack.push_back(memoGet(ParseDecimal(r.Line())));
                break;
            default:
                throw DecodeError(
                    "pickle: unsupported opcode 0x" +
                    std::string("0123456789abcdef").substr((op >> 4) & 0xf, 1) +
                    std::string("0123456789abcdef").substr(op & 0xf, 1) +
                    " (this decoder only understands the opcode subset needed for RPA indexes)");
        }
    }
}

} // namespace pickle
