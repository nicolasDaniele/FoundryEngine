#pragma once

#include <array>
#include <cstddef>

enum class Key { W, A, S, D, Space, T, Count };
enum class MouseButton { Left, Count };

/// Per-frame snapshot of the user's input.
///
/// Deliberately knows nothing about Qt or GLFW: the viewport translates
/// platform events into calls on this class, and the scene only reads from it.
/// That keeps the scene code reusable in the standalone game and makes this
/// class trivially unit-testable.
///
/// Typical frame:  (events call Set*/Add*)  ->  scene reads  ->  EndFrame().
class InputState
{
public:
	/// Records a key going down/up. Repeated "down" calls while the key is
	/// already down (OS auto-repeat) do NOT count as a new press.
	void SetKey(Key key, bool down);
	/// True while the key is held.
	bool IsDown(Key key) const;
	/// True only for the frame in which the key went from up to down.
	bool WasPressed(Key key) const;

	void SetMouseButton(MouseButton button, bool down);
	bool IsMouseDown(MouseButton button) const;

	/// Accumulates mouse movement since the last EndFrame().
	/// dy is POSITIVE when the mouse moves UP, matching the convention
	/// IGraphics::CameraOrbit already expects.
	void AddMouseDelta(float dx, float dy);
	float MouseDeltaX() const { return m_mouseDeltaX; }
	float MouseDeltaY() const { return m_mouseDeltaY; }

	/// Clears everything that is only valid for one frame (press edges and
	/// mouse deltas). Held keys/buttons are kept.
	void EndFrame();

	/// Releases every key and button and clears deltas. Call it when the
	/// viewport loses focus, otherwise a key released elsewhere stays "stuck".
	void Reset();

private:
	static constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);
	static constexpr std::size_t kButtonCount = static_cast<std::size_t>(MouseButton::Count);

	std::array<bool, kKeyCount> m_keyDown{};
	std::array<bool, kKeyCount> m_keyPressed{};
	std::array<bool, kButtonCount> m_buttonDown{};
	float m_mouseDeltaX = 0.0f;
	float m_mouseDeltaY = 0.0f;
};
