#include "common/MaskRle.h"

#include <QtEndian>
#include <algorithm>
#include <cstring>
#include <set>

namespace dltool::common {
namespace {
void appendWord(QByteArray &buf, quint32 word)
{
    char b[4];
    qToLittleEndian(word, b);
    buf.append(b, 4);
}

bool validSize(int w, int h)
{
    return w > 0 && h > 0 && w <= 65536 && h <= 65536;
}

// Sweep the orthogonal axis. Paired boundaries encode active intervals even for solid 4K regions.
template<class F>
void transposeRuns(const std::vector<MaskRun> &runs, int columns, F emitRun)
{
    std::vector<std::vector<int>> events(columns + 1);
    for (auto r : runs)
    {
        events[r.col_begin].push_back(r.row);
        events[r.col_end + 1].push_back(r.row);
    }
    std::set<int> edges;
    for (int x = 0; x < columns; ++x)
    {
        for (int y : events[x])
            for (int edge : {y, y + 1})
            {
                auto [it, inserted] = edges.insert(edge);
                if (!inserted)
                    edges.erase(it);
            }
        for (auto it = edges.begin(); it != edges.end();)
        {
            int a = *it++;
            int b = *it++;
            emitRun(MaskRun{x, a, b - 1});
        }
    }
}
} // namespace

bool MaskRle::isMaskBlob(const QByteArray &b) noexcept
{
    return b.startsWith("MRLE");
}

bool MaskRle::isMaskBlob(const std::vector<uint8_t> &b) noexcept
{
    return b.size() >= 4 && std::memcmp(b.data(), "MRLE", 4) == 0;
}

QByteArray MaskRle::toByteArray() const
{
    if (!validSize(width_, height_))
        return {};
    QByteArray payload;
    payload.reserve(qsizetype(runs_.size()) * 12);
    for (auto r : runs_)
    {
        appendWord(payload, r.row);
        appendWord(payload, r.col_begin);
        appendWord(payload, r.col_end);
    }
    char flags = 0;
    if (payload.size() >= 256)
    {
        auto z = qCompress(payload, 6);
        if (!z.isEmpty() && z.size() < payload.size())
        {
            flags = 1;
            payload.swap(z);
        }
    }
    QByteArray blob("MRLE", 4);
    blob.append(char(1));
    blob.append(flags);
    appendWord(blob, width_);
    appendWord(blob, height_);
    appendWord(blob, quint32(runs_.size()));
    return blob + payload;
}

std::vector<uint8_t> MaskRle::toBlob() const
{
    auto b = toByteArray();
    return {b.begin(), b.end()};
}

bool MaskRle::fromBlob(const std::vector<uint8_t> &b, MaskRle &out)
{
    return fromByteArray(QByteArray::fromRawData(reinterpret_cast<const char *>(b.data()), qsizetype(b.size())), out);
}

bool MaskRle::fromByteArray(const QByteArray &b, MaskRle &out)
{
    out = {};
    if (!isMaskBlob(b) || b.size() < 18 || b[4] != 1 || (b[5] != 0 && b[5] != 1))
        return false;
    const char *p = b.constData();
    int         w = qFromLittleEndian<qint32>(p + 6), h = qFromLittleEndian<qint32>(p + 10);
    quint32     n = qFromLittleEndian<quint32>(p + 14);
    if (!validSize(w, h) || n > qint64(w) * h)
        return false;
    qint64     len = 12LL * n;
    QByteArray raw = QByteArray::fromRawData(p + 18, b.size() - 18);
    if (b[5])
    {
        if (raw.size() < 5 || !len || qFromBigEndian<quint32>(raw.constData()) != len
            || len > qint64(raw.size()) * 1032)
            return false;
        raw = qUncompress(raw);
    }
    if (len != raw.size())
        return false;
    std::vector<MaskRun> rs;
    rs.reserve(n);
    auto d = raw.constData();
    for (quint32 i = 0; i < n; ++i, d += 12)
    {
        int y = qFromLittleEndian<qint32>(d), x = qFromLittleEndian<qint32>(d + 4),
            e = qFromLittleEndian<qint32>(d + 8);
        if (y < 0 || y >= h || x < 0 || e < x || e >= w)
            return false;
        rs.push_back({y, x, e});
    }
    out = {w, h, std::move(rs)};
    return true;
}

std::string MaskRle::encodeCocoCompressedRle() const
{
    if (!validSize(width_, height_))
        return {};
    std::string result;
    int64_t     prev[2] = {}, n = 0, cursor = 0, foreground = 0;
    auto        put = [&](int64_t v)
    {
        int64_t d     = v - (n > 2 ? prev[n % 2] : 0);
        prev[n++ % 2] = v;
        bool more;
        do
        {
            int c = int(d & 31);
            d >>= 5;
            more = (c & 16) ? d != -1 : d != 0;
            result.push_back(char(48 + c + (more ? 32 : 0)));
        }
        while (more);
    };
    transposeRuns(runs_, width_,
                  [&](MaskRun r)
                  {
                      int64_t a = int64_t(r.row) * height_ + r.col_begin, len = r.col_end - r.col_begin + 1;
                      if (a != cursor || !foreground)
                      {
                          if (foreground)
                              put(foreground);
                          put(a - cursor);
                          foreground = 0;
                      }
                      foreground += len;
                      cursor = a + len;
                  });
    if (foreground)
        put(foreground);
    if (auto tail = int64_t(width_) * height_ - cursor; tail)
        put(tail);
    return result;
}

bool MaskRle::decodeCocoUncompressedRle(const std::vector<int64_t> &counts, int w, int h, MaskRle &out)
{
    out = {};
    if (!validSize(w, h) || counts.empty())
        return false;
    int64_t              total = int64_t(w) * h, offset = 0;
    bool                 fg = false;
    std::vector<MaskRun> vertical;
    for (auto len : counts)
    {
        if (len < 0 || len > total - offset)
            return false;
        auto end = offset + len;
        if (fg)
        {
            while (offset < end)
            {
                int x = int(offset / h), y = int(offset % h), span = int(std::min<int64_t>(end - offset, h - y));
                vertical.push_back({x, y, y + span - 1});
                offset += span;
            }
        }
        offset = end;
        fg     = !fg;
    }
    if (offset != total)
        return false;
    std::vector<MaskRun> rs;
    transposeRuns(vertical, h, [&](MaskRun r) { rs.push_back(r); });
    out = {w, h, std::move(rs)};
    return true;
}

bool MaskRle::decodeCocoCompressedRle(const std::string &counts, int w, int h, MaskRle &out)
{
    out = {};
    if (!validSize(w, h))
        return false;
    std::vector<int64_t> ns;
    size_t               i = 0;
    while (i < counts.size())
    {
        int     c, bits = 0;
        int64_t v = 0;
        do
        {
            if (i == counts.size() || bits >= 40)
                return false;
            c = int(static_cast<unsigned char>(counts[i++])) - 48;
            if (c < 0 || c > 63)
                return false;
            v |= int64_t(c & 31) << bits;
            bits += 5;
        }
        while (c & 32);
        if (c & 16)
            v -= int64_t(1) << bits;
        if (ns.size() > 2)
            v += ns[ns.size() - 2];
        if (v < 0 || v > int64_t(w) * h)
            return false;
        ns.push_back(v);
    }
    return decodeCocoUncompressedRle(ns, w, h, out);
}
} // namespace dltool::common
