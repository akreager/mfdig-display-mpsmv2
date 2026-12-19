#pragma once
// MFDIG panel link, protocol 2: bounded line framing shared by target and host.
// One ASCII line per frame: TYPE SEQ key=value ... *CRC\n, at most 200 bytes
// including LF. CRC-16/CCITT-FALSE over the body before " *", 4 upper-case hex.
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace mfdig::panel {
using std::string_view;

constexpr unsigned MaxLine = 200;          // including LF
constexpr unsigned MaxBody = MaxLine - 7;  // before " *XXXX\n"
constexpr unsigned MaxFields = 24;

std::uint16_t crc16(string_view body);

struct Field {
    string_view key, value;  // value excludes quotes
    bool quoted;
};

// A CRC-checked body split into TYPE, SEQ and fields. Views point into the
// reader's buffer and are valid until the next feed().
struct Frame {
    string_view type;
    std::uint16_t seq = 0;
    Field fields[MaxFields];
    std::uint8_t count = 0;
    bool parse(string_view body);
    const Field* find(string_view key) const;
    bool is(string_view t) const { return type == t; }
};

class LineReader {
public:
    enum class Event : std::uint8_t { None, Line, Overlong, BadCrc, Malformed };
    Event feed(char byte);
    string_view body() const { return {line_, bodySize_}; }
    void reset() { used_ = 0; dropping_ = false; }

private:
    char line_[MaxLine - 1];  // LF is the 200th byte at most
    std::uint8_t used_ = 0, bodySize_ = 0;
    bool dropping_ = false;
};

// Result of reading one field. Unknown is the explicit "-" sentinel.
enum class Got : std::uint8_t { Ok, Missing, Unknown, Bad };

Got readU32(const Frame& f, string_view key, std::uint32_t max, std::uint32_t& out);
Got readI32(const Frame& f, string_view key, std::int32_t min, std::int32_t max, std::int32_t& out);
Got readHex(const Frame& f, string_view key, std::uint32_t& out);  // 1-8 hex digits
Got readToken(const Frame& f, string_view key, char* out, std::size_t cap);
// Quoted ASCII with escapes ^d middle dot, ^n en dash, ^m em dash, ^o degree,
// ^e ellipsis and ^^ caret. The decoded panel bytes fit cap - 1.
Got readText(const Frame& f, string_view key, char* out, std::size_t cap);
// Clock HHMM or HHMMSS. Returns seconds after midnight.
Got readClock(const Frame& f, string_view key, bool seconds, std::int32_t& out);

class Writer {
public:
    void begin(string_view type, std::uint16_t seq);
    void token(string_view key, string_view value);
    void number(string_view key, std::uint32_t value);
    void signedNumber(string_view key, std::int32_t value);
    void hex(string_view key, std::uint32_t value);
    void text(string_view key, string_view value);  // printable ASCII, no '"' or '^'
    bool finish();
    string_view line() const { return {buf_, n_}; }
    bool ok() const { return !bad_; }

private:
    void put(char c);
    void put(string_view s);
    void key(string_view k);
    char buf_[MaxLine];
    unsigned n_ = 0;
    bool bad_ = false;
};
}  // namespace mfdig::panel
