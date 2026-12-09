#version 450
// Solid vertex-colour pass. The textured and blended variants will be added
// as separate Xenos programs after this path is established.
layout(location = 0) in vec4 v_color;
layout(location = 0) out vec4 o_color;

void main()
{
    o_color = v_color;
}
