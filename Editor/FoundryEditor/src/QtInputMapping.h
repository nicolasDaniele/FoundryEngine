#pragma once

#include <optional>
#include <QtCore/qnamespace.h>
#include "InputState.h"

/// Translates a Qt key code (QKeyEvent::key()) into the engine-side Key.
/// Returns std::nullopt for keys the scene doesn't care about.
inline std::optional<Key> KeyFromQt(int qtKey)
{
	switch (qtKey)
	{
	case Qt::Key_W:     return Key::W;
	case Qt::Key_A:     return Key::A;
	case Qt::Key_S:     return Key::S;
	case Qt::Key_D:     return Key::D;
	case Qt::Key_Space: return Key::Space;
	case Qt::Key_T:     return Key::T;
	default:            return std::nullopt;
	}
}
