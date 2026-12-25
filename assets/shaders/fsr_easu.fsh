// Bicubic upscale fallback for FSR-EASU.
// The original EASU tap functions exceed xost's inlining/register limits.

#ifdef GL_ES
precision mediump float;
precision mediump int;
#endif

uniform sampler2D sampler0;
uniform vec2 u_texelDelta;
varying vec2 v_texcoord0;

void main() {
	vec2 texSize = vec2(1.0) / u_texelDelta;
	vec2 ip = v_texcoord0 * texSize;
	vec2 fp = fract(ip);
	vec2 base = floor(ip) - vec2(0.5);
	vec3 acc = vec3(0.0);
	float wsum = 0.0;
	for (int y = 0; y < 4; y++) {
		float dy = abs(float(y) - 0.5 - fp.y);
		float dy2 = dy * dy;
		float wy = 0.5 * ((2.0 - 5.0 * dy2 + 3.0 * dy2 * dy) * step(dy, 1.0)
			+ (4.0 - 8.0 * dy + 5.0 * dy2 - dy2 * dy) * step(1.0, dy) * step(dy, 2.0));
		for (int x = 0; x < 4; x++) {
			float dx = abs(float(x) - 0.5 - fp.x);
			float dx2 = dx * dx;
			float wx = 0.5 * ((2.0 - 5.0 * dx2 + 3.0 * dx2 * dx) * step(dx, 1.0)
				+ (4.0 - 8.0 * dx + 5.0 * dx2 - dx2 * dx) * step(1.0, dx) * step(dx, 2.0));
			vec3 c = texture2D(sampler0, (base + vec2(float(x), float(y))) * u_texelDelta).xyz;
			float w = wx * wy;
			acc += c * w;
			wsum += w;
		}
	}
	gl_FragColor = vec4(acc / wsum, 1.0);
}
