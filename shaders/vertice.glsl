// Posição dos vértices: retângulos do jogo, tela cheia e cacos de vidro.
layout(location = 0) in vec4 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_color;
layout(location = 3) in vec4 a_fx;

void vs_main() {
	vec2 p = (a_pos.xy - pass_from) * pass_scale / pass_size * 2.0 - 1.0;
	gl_Position = vec4(p.x, p.y * pass_flip, 0.0, 1.0);
	uv = a_uv;
	color = a_color;
	fx = a_fx;
}

// Um triângulo que cobre a tela inteira, para os efeitos.
void vs_full() {
	uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	gl_Position = vec4((uv.x * 2.0 - 1.0), (uv.y * 2.0 - 1.0) * pass_flip, 0.0, 1.0);
	color = vec4(1);
	fx = vec4(0);
}

// Cacos: posição em unidades da tela, com profundidade de verdade (w).
void vs_caco() {
	vec2 p = a_pos.xy / SCREEN * 2.0 - 1.0;
	gl_Position = vec4(p * a_pos.w, a_pos.z * a_pos.w, a_pos.w);
#ifdef VULKAN
	gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;
#endif
	uv = a_uv;
	color = a_color;
	fx = a_fx;
}
