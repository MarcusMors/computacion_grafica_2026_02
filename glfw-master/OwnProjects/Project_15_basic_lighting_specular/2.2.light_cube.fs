#version 330 core
// Fragment shader of the lamp: plain white, no lighting math. A separate shader so that later changes to the
// lighting shader never change how the lamp looks.
out vec4 FragColor;

void main()
{
  FragColor = vec4(1.0);// set all 4 vector values to 1.0
}
