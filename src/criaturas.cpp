// Como os inimigos do segundo ato pensam. A tabela de vida, dano e velocidade está em seres.cpp.
#include "jogo.h"
#include "mundo.h"
#include "som.h"

static constexpr float HIT = 0.25f;

/// Anda, avisa, golpeia e descansa. O que muda de um para outro está em attack() e na distância que cada um prefere.
/// "to" aponta para o herói, ou para onde ele foi visto por último; "sees" diz se o inimigo está atrás dele.
void Enemy::fighter(V2 to, bool sees, float dt) {
	Player* pl = world->player;
	float dist = to.len(), cold = chill > 0 ? 0.6f : 1.0f;
	bool floats = data->flies;
	if (floats) art.at.y = -4 + std::sin(time * 3) * 2;
	if (cold < 1) act += dt * (1 - cold);                 // com frio, tudo demora mais
	if (state == "wind") {
		float k = 1 - act / wind();
		art.pose("wind", k);
		art.fat = 0.15f * std::clamp(k, 0.0f, 1.0f);      // se encolhe, juntando força
		art.tilt = -aim.x * 0.12f * std::clamp(k, 0.0f, 1.0f);
		if (k < 0.7f) {
			aim = to.norm();
			art.face(aim);
		}
		move = {};
		if (act <= 0) {
			state = "hit";
			act = HIT;
			thrown = false;
			jolt(-0.42f, aim.x * 0.5f);                  // e se estica no golpe
			attack(to);
		}
		return;
	}
	if (state == "hit") {
		float k = 1 - act / HIT;
		art.pose("hit", k);
		bool melee = data->style == MELEE || data->style == BLINK || data->style == WOLF || data->style == LEAPER;
		if (data->style == MELEE || data->style == BLINK) world->swipe(center(), aim, data->reach, 1.15f, k * 1.25f, hex(data->color).mul(1.35f));
		if (data->style == WOLF || data->style == LEAPER) if (rnd() < 0.5f) world->fade_copy(*this);
		if (melee && !thrown && k > 0.1f && k < 0.75f && !pl->dead && world->clear(pos, pl->pos)) {
			V2 d = pl->center() - center();
			float reach = data->style == WOLF ? 13.0f : data->reach;
			if (d.len() < reach + 5 * admin.body && (d.len() < 11 || d.norm().dot(aim) > 0.35f)) {
				thrown = true;
				pl->hurt(harm(), center());
				if (kind == "afogado" || kind == "sapo") pl->poison(0.3f);
				if (kind == "monge") pl->slowed = 0.8f;
			}
		}
		if (data->style == LEAPER) art.at.y = -10 * std::sin(std::clamp(k, 0.0f, 1.0f) * PI);
		move = move * std::exp(-5 * dt);
		if (act <= 0) {
			move = {};
			art.at.y = floats ? art.at.y : 0;
			if (--left > 0 && visible && dist < data->reach + 34) {
				state = "wind";
				act = wind() * 0.55f;
			} else {
				left = data->hits;
				state = "rest";
				act = rest() * rnd(0.7f, 1.3f);
			}
		}
		return;
	}
	if (state == "rest") {
		move = {};
		if (data->style == WOLF || data->style == ARCHER || data->style == EYE) move = -to.norm() * (speed() * 0.6f);
		art.face(to);
		art.loop(move.zero() ? "idle" : "walk", dt);
		if (act <= 0) state = "walk";
		return;
	}
	// andando
	if (!sees) {
		wander();
		art.face(move.zero() ? look : move);
		art.loop(move.zero() ? "idle" : "walk", dt);
		return;
	}
	art.face(to);
	if (!visible) {                                       // vai até onde viu você por último
		move = to.norm() * (speed() * 1.05f);
		art.loop("walk", dt, 1.2f);
		return;
	}
	V2 d = to.norm(), side = d.side() * (std::sin(time * 0.9f + home.x) > 0 ? 1.0f : -1.0f);
	float near_ = 0;
	switch (data->style) {
	case ARCHER: near_ = 105; break;
	case CASTER: near_ = 72; break;
	case EYE: near_ = 84; break;
	case WOLF: near_ = 52; break;
	case BREATH: near_ = 30; break;
	default: near_ = data->reach - 5;
	}
	if (dist > near_ + 10) move = d * (speed() * (dist > 95 && data->style != ARCHER ? 1.3f : 1.0f));      // de longe, corre
	else if (dist < near_ - 14) move = -d * (speed() * 0.8f) + side * (speed() * 0.3f);
	else move = side * (speed() * (data->style == WOLF ? 0.9f : 0.45f));
	for (Foe* f : world->foes())                          // não se amontoam
		if (f != this && f->pos.dist(pos) < 15) move += (pos - f->pos).norm() * 26;
	art.loop("walk", dt, data->style == WOLF ? 1.4f : 1.0f);
	if (wait > 0) return;
	if (data->style == BLINK && dist > 60) {              // some e aparece atrás de você
		V2 p = pl->pos - pl->facing * 20;
		if (world->walkable(p) && !world->is_water(p)) {
			world->burst(center(), hex("7a5ad0"), 18);
			world->fade_copy(*this);
			pos = p;
			world->burst(center(), hex("7a5ad0"), 18);
			sfx::play("magia", 0.2f, -14);
			wait = 1.7f;
			state = "wind";
			act = wind() * 1.45f;
			return;
		}
	}
	bool ready = dist < data->reach + (data->style == MELEE ? 2 : 6);
	if (data->style == LEAPER) ready = dist < 100;
	if (ready) {
		state = "wind";
		act = wind();
		wait = 0.2f;
	}
}

void Enemy::attack(V2 to) {
	V2 mouth = center() + aim * 8;
	switch (data->style) {
	case MELEE:
	case BLINK:
		move = aim * (data->heavy ? 85.0f : 145.0f);
		sfx::play("swing", 0.25f, -9);
		if (kind == "forjado") {                          // o martelo racha o chão
			thrown = true;
			move = {};
			world->zone(Zone::CIRCLE, pos + aim * 18, 21, 0.05f, harm(), "fogo", this);
			world->player->shake = std::max(world->player->shake, 2.0f);
			world->debris(pos + aim * 18, {0.45f, 0.38f, 0.34f}, 8);
		}
		break;
	case WOLF:
		move = aim * 250;
		sfx::play("dash", 0.2f, -10);
		break;
	case LEAPER:
		if (to.len() > 46) {
			thrown = true;
			for (float a : {-0.22f, 0.0f, 0.22f}) {
				Shot* s = world->shoot(mouth, V2::dir(aim.angle() + a) * 125, harm() - 2, false, 18);
				s->life = 1.1f;
				if (a == 0) s->puddle = "lodo";
			}
			sfx::play("lodo", 0.2f, -10);
		} else move = aim * 170;
		break;
	case ARCHER:
		world->shoot(mouth, (to + pl_lead(to.len() / 235)).norm() * 235, harm(), false, 20)->life = 1.6f;      // mira onde você vai estar
		sfx::play("flecha", 0.1f, -9);
		break;
	case CASTER: {
		Shot* s = world->shoot(mouth, V2::dir(aim.angle() + rnd(-0.5f, 0.5f)) * 88, harm(), false, 28);
		s->home = 1.3f;
		s->life = 3.2f;
		sfx::play("magia", 0.2f, -12);
		break;
	}
	case BREATH: {
		Zone* z = world->zone(Zone::CONE, center() + aim * 5 + V2(0, 5), 50, 0.02f, harm(), "fogo", this);
		z->dir = aim;
		z->wide = 0.48f;
		z->live = 0.35f;
		break;
	}
	case EYE: {
		Zone* z = world->zone(Zone::LINE, center() + V2(0, 14), 170, 0.36f, harm(), "noite", this);
		z->dir = aim;
		z->wide = 9;
		break;
	}
	default: break;
	}
}
