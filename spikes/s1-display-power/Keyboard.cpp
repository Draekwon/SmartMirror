#include "Keyboard.h"

#include <QSocketNotifier>

#include <unistd.h>

KeyboardInput::KeyboardInput(QObject *parent) : QObject(parent)
{
    if (!isatty(STDIN_FILENO))
        return; // piped or running as a service -- no keys available

    if (tcgetattr(STDIN_FILENO, &m_savedAttrs) != 0)
        return;

    termios attrs = m_savedAttrs;
    // ICANON off -> deliver bytes immediately instead of buffering a line.
    // ECHO   off -> don't print the keystroke into our own console report.
    // ISIG stays ON so Ctrl-C still works and power still gets restored.
    attrs.c_lflag &= ~(ICANON | ECHO);
    attrs.c_cc[VMIN] = 1;  // return as soon as one byte is available
    attrs.c_cc[VTIME] = 0; // ...with no timeout

    if (tcsetattr(STDIN_FILENO, TCSANOW, &attrs) != 0)
        return;

    m_raw = true;

    // Let the Qt event loop tell us when stdin has something, rather than
    // blocking on read() -- the UI has to keep animating.
    m_notifier = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &KeyboardInput::onReadable);
}

KeyboardInput::~KeyboardInput()
{
    restore();
}

void KeyboardInput::restore()
{
    if (!m_raw)
        return;
    tcsetattr(STDIN_FILENO, TCSANOW, &m_savedAttrs);
    m_raw = false;
}

void KeyboardInput::onReadable()
{
    char buf[32];
    const ssize_t n = ::read(STDIN_FILENO, buf, sizeof(buf));
    if (n <= 0)
        return;

    for (ssize_t i = 0; i < n; ++i)
        Q_EMIT keyPressed(buf[i]);
}
