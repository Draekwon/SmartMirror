#pragma once

#include <QObject>
#include <termios.h>

class QSocketNotifier;

/*
 * Single-keypress input read from stdin.
 *
 * WHY STDIN AND NOT QML Keys
 *
 * The Pi is headless and you drive it over SSH, so there is usually no keyboard
 * plugged into it at all. Qt's eglfs gets key events from evdev/libinput, i.e.
 * from hardware attached to the Pi -- which would mean walking over to it. The
 * SSH session's stdin is the input device you actually have.
 *
 * (Main.qml also has a Keys handler, so a USB keyboard on the Pi works too.
 * Both routes end in the same slot.)
 *
 * HOW SINGLE KEYPRESSES WORK
 *
 * A terminal is in "canonical" mode by default: the kernel buffers a whole line
 * and only hands it over on Enter. That is why a naive read() needs "5<Enter>".
 * To get a key the instant it is struck we clear the ICANON flag (line
 * buffering) and ECHO (so the keystroke isn't printed into our own report).
 *
 * ISIG is deliberately LEFT ON, so Ctrl-C still raises SIGINT and the normal
 * clean-shutdown path -- which restores display power -- still runs.
 *
 * The original terminal settings are saved and restored in the destructor. If
 * the process is ever killed with -9 the terminal is left un-echoing; type
 * `reset` to fix it.
 */
class KeyboardInput : public QObject
{
    Q_OBJECT

public:
    explicit KeyboardInput(QObject *parent = nullptr);
    ~KeyboardInput() override;

    // False when stdin is not a terminal (piped input, systemd service, ...),
    // in which case no keys will ever arrive and the caller should say so.
    bool isInteractive() const { return m_raw; }

Q_SIGNALS:
    void keyPressed(char key);

private:
    void onReadable();
    void restore();

    QSocketNotifier *m_notifier = nullptr;
    termios m_savedAttrs {};
    bool m_raw = false;
};
