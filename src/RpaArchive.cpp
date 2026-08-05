// RpaArchive.cpp -- see RpaArchive.h for scope/rationale.

#include "RpaArchive.h"

#include "Pickle.h"
#include "../third_party/miniz/miniz_tinfl.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <memory>

namespace rpa {

namespace {

constexpr size_t kMaxHeaderLine = 256;

// Reads the first line of the archive (without the trailing '\n') and
// returns it together with the byte offset just past that '\n', which is
// where header-based versions expect their compressed index to *not*
// necessarily start (the real index offset is given in the header itself;
// this is only used to read the header text).
std::string ReadFirstLine(ISeekableInput &input) {
    size_t toRead = static_cast<size_t>(std::min<uint64_t>(kMaxHeaderLine, input.Size()));
    std::string buf(toRead, '\0');
    input.Seek(0);
    input.ReadExact(buf.data(), toRead);
    size_t nl = buf.find('\n');
    if (nl == std::string::npos)
        throw FormatError("not an RPA archive: no header line found");
    return buf.substr(0, nl);
}

std::vector<std::string> SplitWhitespace(const std::string &s) {
    std::vector<std::string> parts;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && isspace(static_cast<unsigned char>(s[i])))
            i++;
        size_t start = i;
        while (i < s.size() && !isspace(static_cast<unsigned char>(s[i])))
            i++;
        if (i > start)
            parts.push_back(s.substr(start, i - start));
    }
    return parts;
}

uint64_t ParseHex(const std::string &s) {
    if (s.empty())
        throw FormatError("RPA header: expected a hex number, got an empty field");
    errno = 0;
    char *end = nullptr;
    unsigned long long v = strtoull(s.c_str(), &end, 16);
    if (errno != 0 || end == s.c_str() || *end != '\0')
        throw FormatError("RPA header: malformed hex number '" + s + "'");
    return static_cast<uint64_t>(v);
}

struct Header {
    uint64_t indexOffset = 0;
    bool hasKey = false;
    uint64_t key = 0;
};

// ALT-1.0 XORs its key with this fixed constant before use (a short-lived
// mainline Ren'Py variant of RPA-3.0). Verified against unrpa's alt.py.
constexpr uint64_t kAlt1ExtraKey = 0xDABE8DF0u;

Header ParseHeader(const std::string &versionName, const std::vector<std::string> &parts) {
    Header h;
    if (versionName == "RPA-2.0") {
        if (parts.size() < 2)
            throw FormatError("RPA-2.0 header: missing offset field");
        h.indexOffset = ParseHex(parts[1]);
        h.hasKey = false;
    } else if (versionName == "ALT-1.0") {
        if (parts.size() < 3)
            throw FormatError("ALT-1.0 header: missing offset/key fields");
        h.hasKey = true;
        h.key = ParseHex(parts[1]) ^ kAlt1ExtraKey;
        h.indexOffset = ParseHex(parts[2]);
    } else {
        // RPA-3.0, RPA-3.2, RPA-4.0: "<magic> <offset_hex> <key_hex>"
        if (parts.size() < 3)
            throw FormatError(versionName + " header: missing offset/key fields");
        h.indexOffset = ParseHex(parts[1]);
        h.hasKey = true;
        h.key = ParseHex(parts[2]);
    }
    return h;
}

std::string DetectVersion(const std::string &firstLine) {
    static const char *kKnown[] = {"RPA-3.0", "RPA-3.2", "RPA-4.0", "RPA-2.0", "ALT-1.0"};
    for (const char *v : kKnown) {
        size_t len = std::string(v).size();
        if (firstLine.size() >= len && firstLine.compare(0, len, v) == 0)
            return v;
    }
    throw FormatError("not a recognized RPA archive (unknown header, or a legacy RPA-1.0 "
                       ".rpi index file, which this handler does not support)");
}

std::string InflateZlib(const std::string &compressed) {
    size_t outLen = 0;
    void *out = tinfl_decompress_mem_to_heap(
        compressed.data(), compressed.size(), &outLen, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (!out)
        throw FormatError("RPA index: zlib decompression failed (corrupt or truncated archive)");
    std::unique_ptr<void, decltype(&free)> guard(out, &free);
    return std::string(static_cast<char *>(out), outLen);
}

const std::string &AsStringLike(const pickle::ValuePtr &v, const char *what) {
    if (!v || (v->type != pickle::Type::Str && v->type != pickle::Type::Bytes))
        throw FormatError(std::string("RPA index: expected a string for ") + what);
    return v->bytesVal;
}

int64_t AsInt(const pickle::ValuePtr &v, const char *what) {
    if (!v || v->type != pickle::Type::Int)
        throw FormatError(std::string("RPA index: expected an integer for ") + what);
    return v->intVal;
}

void ConvertIndex(const pickle::ValuePtr &root, const Header &header, Archive &out) {
    if (!root || root->type != pickle::Type::Dict)
        throw FormatError("RPA index: top-level pickle object is not a dict");

    out.entries.reserve(root->dictItems.size());
    for (auto &kv : root->dictItems) {
        std::string path = AsStringLike(kv.first, "an index filename");

        const pickle::ValuePtr &entryList = kv.second;
        if (!entryList || entryList->type != pickle::Type::List || entryList->items.empty())
            throw FormatError("RPA index: entry for '" + path + "' has no data tuple");

        // Ren'Py's own writer, and every reader we checked, only ever use
        // (and only ever produce) a single-element list here; extra
        // elements (if any real-world archive has them) are ignored, to
        // match unrpa's own behavior.
        const pickle::ValuePtr &tup = entryList->items.front();
        if (!tup || tup->type != pickle::Type::Tuple || (tup->items.size() != 2 && tup->items.size() != 3))
            throw FormatError("RPA index: entry for '" + path + "' has a malformed data tuple");

        int64_t rawOffset = AsInt(tup->items[0], "an entry offset");
        int64_t rawLength = AsInt(tup->items[1], "an entry length");
        std::string prefix = tup->items.size() == 3 ? AsStringLike(tup->items[2], "an entry prefix") : std::string();

        Entry e;
        e.path = std::move(path);
        e.prefix = std::move(prefix);
        if (header.hasKey) {
            e.offset = static_cast<uint64_t>(rawOffset) ^ header.key;
            e.length = static_cast<uint64_t>(rawLength) ^ header.key;
        } else {
            e.offset = static_cast<uint64_t>(rawOffset);
            e.length = static_cast<uint64_t>(rawLength);
        }
        if (e.length < e.prefix.size())
            throw FormatError("RPA index: entry for '" + e.path + "' has a prefix longer than its total length");

        out.entries.push_back(std::move(e));
    }
}

} // namespace

Archive Open(ISeekableInput &input) {
    std::string firstLine = ReadFirstLine(input);
    std::string versionName = DetectVersion(firstLine);
    std::vector<std::string> parts = SplitWhitespace(firstLine);
    Header header = ParseHeader(versionName, parts);

    if (header.indexOffset > input.Size())
        throw FormatError("RPA header: index offset is past the end of the file");

    std::string compressed(static_cast<size_t>(input.Size() - header.indexOffset), '\0');
    input.Seek(header.indexOffset);
    input.ReadExact(compressed.data(), compressed.size());

    std::string pickled = InflateZlib(compressed);
    pickle::ValuePtr root = pickle::Decode(
        reinterpret_cast<const uint8_t *>(pickled.data()), pickled.size());

    Archive out;
    out.versionName = versionName;
    ConvertIndex(root, header, out);
    return out;
}

std::string ReadEntry(ISeekableInput &input, const Entry &entry) {
    std::string out;
    out.reserve(static_cast<size_t>(entry.length));
    out.append(entry.prefix);

    uint64_t remaining = entry.length - entry.prefix.size();
    if (remaining > 0) {
        std::string tail(static_cast<size_t>(remaining), '\0');
        input.Seek(entry.offset);
        input.ReadExact(tail.data(), tail.size());
        out.append(tail);
    }
    return out;
}

} // namespace rpa
