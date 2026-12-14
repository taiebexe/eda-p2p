#include "core/FrameCodec.h"

#include <QtEndian>

QByteArray FrameCodec::encode(const QByteArray& payload)
{
    if (payload.size() > static_cast<qsizetype>(MaxFrameSize))
        return {};

    QByteArray frame(HeaderSize, Qt::Uninitialized);
    // Big Endian = Netzwerk-Byte-Reihenfolge (unabhängig von x86/ARM).
    qToBigEndian<quint32>(static_cast<quint32>(payload.size()), frame.data());
    frame.append(payload);
    return frame;
}

void FrameCodec::append(const QByteArray& bytes)
{
    m_buffer.append(bytes);
}

FrameCodec::Result FrameCodec::next(QByteArray& frameOut)
{
    if (m_buffer.size() < HeaderSize)
        return Result::NeedMoreData;

    // Header erst entfernen, wenn auch alle Nutzdaten vollständig im Puffer liegen.
    const quint32 length = qFromBigEndian<quint32>(m_buffer.constData());
    if (length > MaxFrameSize)
        return Result::Error;

    if (m_buffer.size() - HeaderSize < static_cast<qsizetype>(length))
        return Result::NeedMoreData;

    frameOut = m_buffer.mid(HeaderSize, length);
    m_buffer.remove(0, HeaderSize + static_cast<qsizetype>(length));
    return Result::Frame;
}
