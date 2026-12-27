#include "InputState.h"

void InputState::SetKey(Key key, bool down)
{
	const std::size_t i = static_cast<std::size_t>(key);

	// Only an up -> down transition is a "press". This is what makes
	// toggles (like the T key) immune to OS key auto-repeat.
	if (down && !m_keyDown[i])
		m_keyPressed[i] = true;

	m_keyDown[i] = down;
}

bool InputState::IsDown(Key key) const
{
	return m_keyDown[static_cast<std::size_t>(key)];
}

bool InputState::WasPressed(Key key) const
{
	return m_keyPressed[static_cast<std::size_t>(key)];
}

void InputState::SetMouseButton(MouseButton button, bool down)
{
	m_buttonDown[static_cast<std::size_t>(button)] = down;
}

bool InputState::IsMouseDown(MouseButton button) const
{
	return m_buttonDown[static_cast<std::size_t>(button)];
}

void InputState::AddMouseDelta(float dx, float dy)
{
	m_mouseDeltaX += dx;
	m_mouseDeltaY += dy;
}

void InputState::EndFrame()
{
	m_keyPressed.fill(false);
	m_mouseDeltaX = 0.0f;
	m_mouseDeltaY = 0.0f;
}

void InputState::Reset()
{
	m_keyDown.fill(false);
	m_keyPressed.fill(false);
	m_buttonDown.fill(false);
	m_mouseDeltaX = 0.0f;
	m_mouseDeltaY = 0.0f;
}
