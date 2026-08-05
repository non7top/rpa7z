// RpaArchive.h
//
// Parses Ren'Py .rpa archive headers and indexes, and reads out individual
// entries' decoded content. Talks to the underlying archive only through
// ISeekableInput, so the same code drives both plain file-based native
// tests and the COM IInStream the 7-Zip plugin is handed.
//
// Format facts here (header line shapes, XOR-obfuscation scheme, prefix +
// length semantics) were verified against Ren'Py's own archiver
// (launcher/game/archiver.rpy in github.com/renpy/renpy) and the unrpa
// reference reader (github.com/Lattyware/unrpa), not reconstructed from
// memory.
//
// Supported: RPA-2.0, RPA-3.0, RPA-3.2, RPA-4.0, ALT-1.0.
// Not supported: RPA-1.0 (a separate uncompressed .rpi index file paired
// with a headerless data file -- a distinct, legacy multi-file scheme).

#ifndef RPA7Z_RPAARCHIVE_H
#define RPA7Z_RPAARCHIVE_H

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace rpa {

class FormatError : public std::runtime_error {
public:
    explicit FormatError(const std::string &msg) : std::runtime_error(msg) {}
};

// Abstract random-access byte source. ReadExact must throw on short read.
class ISeekableInput {
public:
    virtual ~ISeekableInput() = default;
    virtual void Seek(uint64_t offset) = 0;
    virtual void ReadExact(void *buf, size_t size) = 0;
    virtual uint64_t Size() = 0;
};

struct Entry {
    std::string path;    // '/'-separated, UTF-8
    uint64_t offset = 0; // absolute file offset of the archive-resident tail of the data
    uint64_t length = 0; // total decoded length, INCLUDING prefix.size()
    std::string prefix;  // literal leading bytes stored directly in the index (often empty)
};

struct Archive {
    std::string versionName; // e.g. "RPA-3.0" -- diagnostics/UI only
    std::vector<Entry> entries;
};

// Reads the header line and index (but no file payload bytes) from `input`.
// Throws FormatError if `input` is not a recognized/supported RPA archive.
Archive Open(ISeekableInput &input);

// Reads one entry's full decoded content: prefix bytes followed by
// (entry.length - prefix.size()) bytes read from the archive at entry.offset.
std::string ReadEntry(ISeekableInput &input, const Entry &entry);

} // namespace rpa

#endif // RPA7Z_RPAARCHIVE_H
