#pragma once

#include <QByteArray>

// TCP-Framing mit 4-Byte-Längenpräfix (quint32, Big Endian):
//   [ 00 00 00 2A ][ 42 Bytes JSON ][ 00 00 00 10 ][ 16 Bytes JSON ] ...
//
// TCP ist ein Bytestrom ohne Nachrichtengrenzen. Ohne Socket-Abhängigkeit,
// damit Stückeln und Zusammenkleben direkt im Unit-Test prüfbar sind.
class FrameCodec
{
public:
    static constexpr int HeaderSize = 4;
    // Obergrenze gegen kaputte Header (16 MiB reicht später auch für Bilder).
    static constexpr quint32 MaxFrameSize = 16 * 1024 * 1024;

    enum class Result { Frame, NeedMoreData, Error };

    static QByteArray encode(const QByteArray& payload);

    void append(const QByteArray& bytes);
    // In einer Schleife aufrufen: ein readyRead kann mehrere Frames enthalten.
    Result next(QByteArray& frameOut);

    qsizetype bufferedBytes() const { return m_buffer.size(); }

private:
    QByteArray m_buffer;
};
