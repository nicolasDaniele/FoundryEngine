// Unit tests for InputState and the Qt -> Key mapping.
//
// How Qt Test works, in short:
//  - Every method in a "private slots:" section is one test case.
//  - Qt runs them in order; before each one it calls init() (if defined), so
//    every test gets a fresh InputState: tests never depend on each other.
//  - QVERIFY(cond) checks a condition, QCOMPARE(actual, expected) compares values
//    and prints both when they differ.
//  - "_data" functions feed one test with many rows (data-driven tests).
//  - QTEST_APPLESS_MAIN generates main() for tests that don't need a QApplication.
//  - Because the class uses Q_OBJECT inside a .cpp, the file ends by including
//    the moc output ("InputStateTests.moc") that CMake's AUTOMOC generates.

#include <QtTest>
#include "InputState.h"
#include "QtInputMapping.h"

class InputStateTests : public QObject
{
	Q_OBJECT

private slots:
	void init() { m_input = InputState(); }

	// --- keys -------------------------------------------------------------
	void keysAreUpByDefault()
	{
		QVERIFY(!m_input.IsDown(Key::W));
		QVERIFY(!m_input.WasPressed(Key::W));
	}

	void pressingAKeyMakesItDownAndPressed()
	{
		m_input.SetKey(Key::W, true);

		QVERIFY(m_input.IsDown(Key::W));
		QVERIFY(m_input.WasPressed(Key::W));
	}

	void keysAreIndependent()
	{
		m_input.SetKey(Key::W, true);

		QVERIFY(!m_input.IsDown(Key::S));
	}

	void autoRepeatDoesNotCreateANewPress()
	{
		m_input.SetKey(Key::T, true);
		m_input.EndFrame();             // the frame that consumed the first press

		m_input.SetKey(Key::T, true);   // OS auto-repeat while still held

		QVERIFY(m_input.IsDown(Key::T));
		QVERIFY(!m_input.WasPressed(Key::T));
	}

	void endFrameClearsPressEdgeButKeepsKeyHeld()
	{
		m_input.SetKey(Key::Space, true);

		m_input.EndFrame();

		QVERIFY(m_input.IsDown(Key::Space));
		QVERIFY(!m_input.WasPressed(Key::Space));
	}

	void releasingAKeyClearsIt()
	{
		m_input.SetKey(Key::A, true);
		m_input.SetKey(Key::A, false);

		QVERIFY(!m_input.IsDown(Key::A));
	}

	void pressingAgainAfterReleaseIsANewPress()
	{
		m_input.SetKey(Key::T, true);
		m_input.EndFrame();
		m_input.SetKey(Key::T, false);

		m_input.SetKey(Key::T, true);

		QVERIFY(m_input.WasPressed(Key::T));
	}

	// --- mouse ------------------------------------------------------------
	void mouseDeltaAccumulatesWithinAFrame()
	{
		m_input.AddMouseDelta(3.0f, 1.0f);
		m_input.AddMouseDelta(2.0f, -4.0f);

		QCOMPARE(m_input.MouseDeltaX(), 5.0f);
		QCOMPARE(m_input.MouseDeltaY(), -3.0f);
	}

	void endFrameResetsMouseDelta()
	{
		m_input.AddMouseDelta(3.0f, 1.0f);

		m_input.EndFrame();

		QCOMPARE(m_input.MouseDeltaX(), 0.0f);
		QCOMPARE(m_input.MouseDeltaY(), 0.0f);
	}

	void mouseButtonStateSurvivesEndFrame()
	{
		m_input.SetMouseButton(MouseButton::Left, true);

		m_input.EndFrame();

		QVERIFY(m_input.IsMouseDown(MouseButton::Left));
	}

	// --- reset (focus lost) -------------------------------------------------
	void resetReleasesEverything()
	{
		m_input.SetKey(Key::W, true);
		m_input.SetMouseButton(MouseButton::Left, true);
		m_input.AddMouseDelta(7.0f, 7.0f);

		m_input.Reset();

		QVERIFY(!m_input.IsDown(Key::W));
		QVERIFY(!m_input.WasPressed(Key::W));
		QVERIFY(!m_input.IsMouseDown(MouseButton::Left));
		QCOMPARE(m_input.MouseDeltaX(), 0.0f);
		QCOMPARE(m_input.MouseDeltaY(), 0.0f);
	}

	// --- Qt key mapping (data-driven: one function, many rows) ---------------
	void qtKeyMapping_data()
	{
		QTest::addColumn<int>("qtKey");
		QTest::addColumn<int>("expectedKey");

		QTest::newRow("W")     << int(Qt::Key_W)     << int(Key::W);
		QTest::newRow("A")     << int(Qt::Key_A)     << int(Key::A);
		QTest::newRow("S")     << int(Qt::Key_S)     << int(Key::S);
		QTest::newRow("D")     << int(Qt::Key_D)     << int(Key::D);
		QTest::newRow("Space") << int(Qt::Key_Space) << int(Key::Space);
		QTest::newRow("T")     << int(Qt::Key_T)     << int(Key::T);
	}

	void qtKeyMapping()
	{
		QFETCH(int, qtKey);
		QFETCH(int, expectedKey);

		const std::optional<Key> key = KeyFromQt(qtKey);

		QVERIFY(key.has_value());
		QCOMPARE(int(*key), expectedKey);
	}

	void unmappedQtKeysAreIgnored()
	{
		QVERIFY(!KeyFromQt(Qt::Key_Q).has_value());
		QVERIFY(!KeyFromQt(Qt::Key_Escape).has_value());
	}

private:
	InputState m_input;
};

QTEST_APPLESS_MAIN(InputStateTests)
#include "InputStateTests.moc"
