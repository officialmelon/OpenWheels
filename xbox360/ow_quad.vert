#version 450
// First native Xenos 2D vertex path: the game-facing equivalent of a coloured
// Cocos triangle batch. Positions are supplied in clip space for this probe.
layout(location = 0) in vec2 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 0) out vec4 v_color;

void main()
{
    gl_Position = vec4(a_position, 0.0, 1.0);
    v_color = a_color;
}
