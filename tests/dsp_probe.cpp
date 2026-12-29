// Prints the theoretical EQ response so test_audio.py can compare it with a recording.
#include "dsp/eq.h"
#include <QJsonDocument>
#include <cstdio>
int main(int argc, char **argv)
{
    const QJsonObject in = QJsonDocument::fromJson(argc > 1 ? argv[1] : "{}").object();
    QJsonArray l, r;
    for (const auto &f : in["freqs"].toArray()) {
        l.append(dsp::eqResponse(in["bands"].toArray(), f.toDouble(), "left"));
        r.append(dsp::eqResponse(in["bands"].toArray(), f.toDouble(), "right"));
    }
    puts(QJsonDocument(QJsonObject{{"left", l}, {"right", r}}).toJson(QJsonDocument::Compact).constData());
}
