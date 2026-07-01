#version 330 core
out vec4 FragColor;
in vec2 TexCoord;

uniform bool useTexture;
uniform sampler2D texture1;
uniform vec4 color;
void main()
{
if(useTexture)
    FragColor = texture(texture1, TexCoord) * color;
else
    FragColor = color;
}
