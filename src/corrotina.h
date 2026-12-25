#pragma once
// Corrotinas (C++20) para escrever a história em sequência:
//     co_await hud.say("Ancião", {...});
// A função para ali e continua quando o jogador fecha a fala.
#include <coroutine>
#include <utility>
#include <vector>

namespace co {
struct Final {
	bool await_ready() noexcept { return false; }
	template <class P> std::coroutine_handle<> await_suspend(std::coroutine_handle<P> h) noexcept {
		auto c = h.promise().next;
		return c ? c : std::coroutine_handle<>(std::noop_coroutine());
	}
	void await_resume() noexcept {}
};
struct Base {
	std::coroutine_handle<> next;
	std::suspend_always initial_suspend() noexcept { return {}; }
	Final final_suspend() noexcept { return {}; }
	void unhandled_exception() { std::terminate(); }
};
}  // namespace co

template <class T> struct Task {
	struct promise_type : co::Base {
		T value{};
		Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
		void return_value(T v) { value = v; }
	};
	std::coroutine_handle<promise_type> h;
	explicit Task(std::coroutine_handle<promise_type> p) : h(p) {}
	Task(Task&& o) noexcept : h(std::exchange(o.h, {})) {}
	Task& operator=(Task&& o) noexcept { std::swap(h, o.h); return *this; }
	~Task() { if (h) h.destroy(); }
	bool await_ready() { return false; }
	std::coroutine_handle<> await_suspend(std::coroutine_handle<> c) { h.promise().next = c; return h; }
	T await_resume() { return h.promise().value; }
};

template <> struct Task<void> {
	struct promise_type : co::Base {
		Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
		void return_void() {}
	};
	std::coroutine_handle<promise_type> h;
	explicit Task(std::coroutine_handle<promise_type> p) : h(p) {}
	Task(Task&& o) noexcept : h(std::exchange(o.h, {})) {}
	Task& operator=(Task&& o) noexcept { std::swap(h, o.h); return *this; }
	~Task() { if (h) h.destroy(); }
	bool await_ready() { return false; }
	std::coroutine_handle<> await_suspend(std::coroutine_handle<> c) { h.promise().next = c; return h; }
	void await_resume() {}
};

/// Aviso com um número: quem espera com co_await recebe o valor de emit().
struct Signal {
	std::coroutine_handle<> waiting;
	int value = 0;
	void emit(int v) { value = v; if (auto h = std::exchange(waiting, {})) h.resume(); }
	bool await_ready() { return false; }
	void await_suspend(std::coroutine_handle<> c) { waiting = c; }
	int await_resume() { return value; }
};

namespace co {
/// Começa uma corrotina sem esperar por ela.
void spawn(Task<void> t);
/// Avança as esperas de tempo. Chamado uma vez por quadro.
void tick(float dt);
void add_timer(float seconds, std::coroutine_handle<> h);
}  // namespace co

/// co_await Delay{0.5f};
struct Delay {
	float seconds;
	bool await_ready() { return false; }
	void await_suspend(std::coroutine_handle<> c) { co::add_timer(seconds, c); }
	void await_resume() {}
};
