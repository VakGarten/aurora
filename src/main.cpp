// A Lenda de Aurora em C++: janela, relógio e ordem do quadro.
#include "cena.h"
#include "console.h"
#include "entrada.h"
#include "historia.h"
#include "hud.h"
#include "jogo.h"
#include "roteiro.h"
#include "som.h"
#include "sistema.h"
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>

/// Ao lado do programa. O jogo de um arquivo só pode estar onde não dá para gravar: aí vai para a pasta do usuário.
static std::wstring save_folder() {
	std::wstring here = root() + L"save" BARRA;
	if (!packed()) return here;
	std::error_code e;
	std::filesystem::create_directories(here, e);
	std::filesystem::path probe = here + L"teste.tmp";
	bool ok = (bool)(std::ofstream(probe) << "ok");
	std::filesystem::remove(probe, e);
	const std::wstring other = sistema::data_folder();
	return ok || other.empty() ? here : other;
}

int run(const std::vector<std::wstring>& args) {
	std::wstring file, out;
	std::string want;
	bool test = false, live = false;                 // "--real": teste no relógio de verdade, com o som ligado e mudo
	for (size_t i = 0; i < args.size(); i++) {
		if (args[i] == L"--roteiro" && i + 1 < args.size()) file = args[i + 1];
		if (args[i] == L"--saida" && i + 1 < args.size()) out = args[i + 1];
		if (args[i] == L"--real") live = true;
		if (args[i] == L"--opengl") want = "opengl";
		if (args[i] == L"--vulkan") want = "vulkan!";
	}
	test = !file.empty();
	live = live || !test;
	if (want.empty() && !test) std::ifstream(std::filesystem::path(save_folder() + L"motor.txt")) >> want;
	auto fail = [&](const std::string& why) {
		if (test) std::ofstream(std::filesystem::path(out + BARRA L"resultado.txt")) << "FALHA  " << why << "\n";
		else sistema::alert(why);
		return 1;
	};
	if (root().empty()) return fail("Não achei as pastas art e shaders perto do programa.");

	std::string error;
	if (!sistema::open(error) || !video::init(test, want, error)) return fail(error);
	sfx::init(!live);
	if (test) sfx::volume(0);
	game.save_path = (test ? out + BARRA : save_folder()) + L"aurora_save.json";
	game.toast = [](const std::string& t) { hud.toast(t); };
	game.look_in_godot = !test && !packed();
	if (test) {
		dice().seed(7);
		if (!script::load(file, out)) return fail("Roteiro não encontrado");
	} else sistema::show();
	story::begin();

	auto last = std::chrono::steady_clock::now();
	float spent = 0;
	int frames = 0, fps = 0;
	while (!story::quit) {
		sistema::pump();
		if (sistema::resized()) {
			const V2i s = sistema::size();
			video::resize(s.x, s.y);
		}
		const auto now = std::chrono::steady_clock::now();
		const float real = std::chrono::duration<float>(now - last).count();
		last = now;
		spent += real;
		frames++;
		if (spent > 0.5f) { fps = (int)std::lround(frames / spent); spent = 0; frames = 0; }
		if (sistema::minimized() && !test) { std::this_thread::sleep_for(std::chrono::milliseconds(30)); continue; }
		float dt = !live ? 1 / 60.0f : std::clamp(real, 0.0f, 1 / 30.0f);     // travadas viram câmera lenta, não saltos

		script::step();
		input::begin_frame();
		story::real_dt = dt;
		console::update(dt);
		co::tick(dt);
		story::update();
		float speed = admin.time * (story::stop > 0 ? 0.05f : 1.0f);
		if (story::world) {
			if (!story::paused && !console::open) {
				int parts = (int)std::ceil(speed);                       // tempo acelerado em passos curtos
				for (int i = 0; i < parts && !story::paused; i++) {
					input::hold(i > 0);
					story::world->update(dt * speed / parts);
				}
				input::hold(false);
			}
			story::world->ambient(dt * std::min(1.0f, speed));
		}
		hud.update(dt);
		sfx::update(dt);
		video::ui.clear();
		if (story::world) story::world->draw();
		hud.draw();
		cena::draw();
		console::draw();
		if (admin.fps && fps > 0) {                              // no meio durante o jogo; no canto livre de cada tela
			bool play = story::playing && (hud.mode == Hud::NONE || hud.mode == Hud::PAGE);
			if (play) ui::text(4, hud.mode == Hud::PAGE ? 74.0f : 167.0f, format("%d FPS", fps), hex("8df0d8").fade(0.8f));
			else ui::text(hud.mode == Hud::BAG ? 258.0f : 276.0f, console::open ? 126.0f : 3.0f, format("%d FPS", fps), hex("8df0d8"), 40, CENTRO);
		}
		video::render(dt, live);
		script::after();
		input::end_frame();
	}
	if (!test && story::playing && (!story::busy || cena::on) && !story::world->player->dead) game.save();     // fechar a janela não perde nada
	story::world.reset();
	sfx::close();
	video::close();
	sistema::close();
	return test ? script::failures() : 0;
}
