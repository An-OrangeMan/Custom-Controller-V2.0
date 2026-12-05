#include <QtTest>
#include "control_frame.h"
#include "session.h"
#include <limits>

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void goldenFrame() {
        ControlFrame f;
        f.session = 0x12345678; f.sequence = 42; f.tick = 1000;
        f.joints = {0, 1, -1, 0.5f, -0.5f, 2};
        const auto bytes = encodeFrame(f);
        const auto golden = QByteArray::fromHex(
            "01010400785634122a000000e8030000"
            "000000000000803f000080bf0000003f000000bf00000040"
            "00003f0001000000");
        QCOMPARE(bytes, golden);
        const auto decoded = decodeFrame(golden);
        QVERIFY(decoded.has_value());
        QCOMPARE(decoded->joints[5], 2.0f);
        QCOMPARE(decoded->session, f.session);
    }
    void invalidFrames() {
        ControlFrame f; f.session = 1;
        const auto valid = encodeFrame(f);
        QVERIFY(!decodeFrame(valid.left(47)));
        QVERIFY(!decodeFrame(valid + 'x'));
        for (const int offset : {0, 1, 42, 43}) {
            auto bad = valid; bad[offset] = char(0xff); QVERIFY(!decodeFrame(bad));
        }
        f.joints[2] = std::numeric_limits<float>::quiet_NaN();
        QVERIFY(encodeFrame(f).isEmpty());
        f.joints[2] = std::numeric_limits<float>::infinity();
        QVERIFY(encodeFrame(f).isEmpty());
        f.joints[2] = 4.0f; QVERIFY(encodeFrame(f).isEmpty());
        f.joints[2] = 0; f.flags = 0x8004; QVERIFY(encodeFrame(f).isEmpty());
        f.flags = 4; f.session = 0; QVERIFY(encodeFrame(f).isEmpty());
    }
    void sequenceWrap() {
        QVERIFY(sequenceNewer(0, 0xffffffffu));
        QVERIFY(sequenceNewer(20, 19));
        QVERIFY(!sequenceNewer(19, 19));
        QVERIFY(!sequenceNewer(18, 19));
        QVERIFY(!sequenceNewer(0x80000000u, 0));
    }
    void armRequiresFreshEcho() {
        Session s; s.connected(1000);
        QVERIFY(!s.requestFollow(true, 1000));
        s.sample({0,0,0,0,0,0}, 1000);
        auto frame = s.nextFrame(1000); QVERIFY(frame);
        QVERIFY(!(frame->flags & Follow));
        QVERIFY(s.echo(*frame, 1010));
        QVERIFY(s.requestFollow(true, 1010));
        QVERIFY(s.following());
        s.tick(1101); // Input older than 100 ms.
        QVERIFY(!s.following());
        QVERIFY(!s.ready(1101));
        QVERIFY(!s.nextFrame(1101)); // Never wrap old angles in new frames.
    }
    void staleAndDuplicateEcho() {
        Session s; s.connected(0); s.sample({0,0,0,0,0,0},0);
        auto first = *s.nextFrame(0);
        auto wrong = first; wrong.session++;
        QVERIFY(!s.echo(wrong, 5));
        wrong = first; wrong.sequence += 10; QVERIFY(!s.echo(wrong, 5));
        wrong = first; wrong.joints[0] = 1; QVERIFY(!s.echo(wrong, 5));
        QVERIFY(s.echo(first, 5));
        QVERIFY(!s.echo(first, 50));
        s.sample({0,0,0,0,0,0},140); s.tick(156);
        QVERIFY(!s.ready(156));
        QVERIFY(s.id() != first.session);
        QVERIFY(!s.echo(first, 157));
    }
    void reconnectNeedsManualEnable() {
        Session s; s.connected(10); s.sample({0,0,0,0,0,0},10);
        auto first = *s.nextFrame(10); QVERIFY(s.echo(first,20));
        QVERIFY(s.requestFollow(true,20));
        s.disconnected(); QVERIFY(!s.following());
        s.connected(30); QVERIFY(s.id()!=first.session);
        s.sample({0,0,0,0,0,0},30);
        auto second=*s.nextFrame(30); QVERIFY(s.echo(second,40));
        QVERIFY(s.ready(40)); QVERIFY(!s.following());
    }
    void echoTimeoutWhileInputFresh() {
        Session s; s.connected(0); s.sample({0,0,0,0,0,0},0);
        const auto first=*s.nextFrame(0); QVERIFY(s.echo(first,5));
        QVERIFY(s.requestFollow(true,5));
        s.sample({0,0,0,0,0,0},150);
        s.tick(155); QVERIFY(s.following()); QVERIFY(s.ready(155));
        s.tick(156); QVERIFY(!s.following()); QVERIFY(!s.ready(156));
        QVERIFY(s.id()!=first.session);
        const auto recovered=*s.nextFrame(157);
        QVERIFY(!(recovered.flags & Follow));
        QVERIFY(s.echo(recovered,158)); QVERIFY(s.ready(158));
        QVERIFY(!s.following());
    }
    void echoRequiresIdenticalFloatBits() {
        Session s; s.connected(0); s.sample({0,0,0,0,0,0},0);
        const auto sent=*s.nextFrame(0);
        auto changed=sent; changed.joints[0]=-0.0f;
        QCOMPARE(changed.joints[0],sent.joints[0]);
        QVERIFY(encodeFrame(changed)!=encodeFrame(sent));
        QVERIFY(!s.echo(changed,1));
        QVERIFY(s.echo(sent,2));
    }
    void invalidInputAndClutch() {
        Session s; s.connected(0); s.sample({0,0,0,0,0,0},0);
        auto f=*s.nextFrame(0); QVERIFY(s.echo(f,1));
        QVERIFY(s.requestFollow(true,1));
        s.setClutch(true);
        QVERIFY(s.nextFrame(20)->flags & Clutch);
        s.sample({0,0,0,0,4,0},30);
        QVERIFY(!s.following()); QVERIFY(!s.nextFrame(30));
    }
};
QTEST_GUILESS_MAIN(CoreTests)
#include "test_core.moc"
