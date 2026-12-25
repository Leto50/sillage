#version 440
layout(location=0) in vec2 qt_TexCoord0;
layout(location=0) out vec4 color;
layout(std140,binding=0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float zoom;
    vec2 extent;
};
layout(binding=1) uniform sampler2D source;
void main(){
    vec2 d=(abs(qt_TexCoord0-0.5)-0.5)*extent+radius;
    float distance=length(max(d,0.0))+min(max(d.x,d.y),0.0)-radius;
    float edge=max(fwidth(distance),0.0001);
    color=texture(source,0.5+(qt_TexCoord0-0.5)/zoom)*qt_Opacity*(1.0-smoothstep(-edge,0.0,distance));
}
