#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#include "motor.h"
#include "sistema.h"
#include "video.h"

#define VK_FIRST(X) X(vkEnumerateInstanceVersion) X(vkCreateInstance)
#define VK_INSTANCE(X) \
	X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceFeatures2) \
	X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkEnumerateDeviceExtensionProperties) \
	X(vkCreateDevice) X(vkGetDeviceProcAddr) X(vkDestroySurfaceKHR) X(vkGetPhysicalDeviceSurfaceSupportKHR) \
	X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfacePresentModesKHR)
#define VK_DEVICE(X) \
	X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkDeviceWaitIdle) X(vkQueueWaitIdle) X(vkQueueSubmit) X(vkQueuePresentKHR) \
	X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) \
	X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) X(vkDestroyImageView) \
	X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) \
	X(vkCreateSampler) X(vkDestroySampler) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout) \
	X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout) X(vkCreateGraphicsPipelines) X(vkDestroyPipeline) \
	X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) X(vkFreeCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkResetCommandBuffer) \
	X(vkCreateFence) X(vkDestroyFence) X(vkWaitForFences) X(vkResetFences) X(vkCreateSemaphore) X(vkDestroySemaphore) \
	X(vkCmdBeginRendering) X(vkCmdEndRendering) X(vkCmdPipelineBarrier2) X(vkCmdBindPipeline) X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdSetDepthTestEnable) \
	X(vkCmdSetDepthWriteEnable) X(vkCmdPushDescriptorSetKHR) X(vkCmdBindVertexBuffers) X(vkCmdDraw) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer)

#define X(n) static PFN_##n n = nullptr;
VK_FIRST(X) VK_INSTANCE(X) VK_DEVICE(X)
#undef X

namespace motor {
namespace {
constexpr int SLOTS = 10, BLOCKS = 3, LATE = 2;
constexpr VkImageLayout OPEN = VK_IMAGE_LAYOUT_GENERAL, READ = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
constexpr VkFormat WIDE[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R8_UNORM, VK_FORMAT_R32_SFLOAT};
constexpr VkFormat DEEP = VK_FORMAT_D32_SFLOAT;

bool good(VkResult r, const char* what) {
	if (r >= 0) return true;
	complain(format("Vulkan: %s falhou (%d)", what, (int)r));
	return false;
}

struct Image {
	VkImage image = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	VkImageView view = VK_NULL_HANDLE;
	VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
	int w = 0, h = 0;
};
struct Buffer {
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	uint8_t* at = nullptr;
	VkDeviceSize size = 0, used = 0;
};
struct Slice { VkBuffer buffer = VK_NULL_HANDLE; VkDeviceSize from = 0, size = 0; };

struct Turn {
	VkCommandBuffer cmd = VK_NULL_HANDLE;
	VkFence done = VK_NULL_HANDLE;
	VkSemaphore ready = VK_NULL_HANDLE;
	std::vector<Buffer> store;
	std::vector<Image> trash;
};

struct Vulkan : Motor {
	VkInstance inst = VK_NULL_HANDLE;
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	VkPhysicalDevice gpu = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties props{};
	VkPhysicalDeviceMemoryProperties memories{};
	uint32_t family = 0;
	VkDevice dev = VK_NULL_HANDLE;
	VkQueue queue = VK_NULL_HANDLE;
	VkCommandPool pool = VK_NULL_HANDLE;
	VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
	VkPipelineLayout pipe_layout = VK_NULL_HANDLE;
	VkSampler samplers[4] = {};
	std::map<std::string, VkShaderModule> modules;
	std::map<std::tuple<std::string, int, int, int, int>, VkPipeline> pipes;
	std::map<unsigned, Image> images;
	unsigned next_id = 1;
	Turn turns[LATE];
	int now = 0;
	bool recording = false, drawing = false;

	VkSwapchainKHR chain = VK_NULL_HANDLE;
	VkFormat chain_format = VK_FORMAT_B8G8R8A8_UNORM;
	VkExtent2D chain_size{};
	std::vector<VkImage> chain_images;
	std::vector<VkImageView> chain_views;
	std::vector<VkSemaphore> chain_done;
	uint32_t chain_at = 0;
	bool chain_vsync = true, chain_old = true, acquired = false;

	struct Aim {
		VkImageView view[3] = {}, depth = VK_NULL_HANDLE;
		int w = 0, h = 0, count = 0, format = 0;
		bool wipe[3] = {}, wipe_depth = false, window = false, none = true;
		VkClearColorValue color[3] = {};
		VkViewport port{};
	} aimed;
	Mix mixed = NONE;
	bool deep = false;
	struct { unsigned id = 0; Sampler s = POINT; } seen[SLOTS];
	std::vector<uint8_t> blocks[BLOCKS];
	Slice block_at[BLOCKS], loaded[2];
	bool block_new[BLOCKS] = {}, slots_new = true;
	VkPipeline bound = VK_NULL_HANDLE;
	VkBuffer bound_vertices = VK_NULL_HANDLE;
	VkDeviceSize bound_from = ~0ull;

	~Vulkan() override { close(); }

	int memory_kind(uint32_t bits, VkMemoryPropertyFlags want) const {
		for (uint32_t i = 0; i < memories.memoryTypeCount; i++)
			if ((bits >> i & 1) && (memories.memoryTypes[i].propertyFlags & want) == want) return (int)i;
		return -1;
	}
	VkDeviceMemory reserve(const VkMemoryRequirements& need, VkMemoryPropertyFlags want) {
		int kind = memory_kind(need.memoryTypeBits, want);
		if (kind < 0) kind = memory_kind(need.memoryTypeBits, want & (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT));
		VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, need.size, (uint32_t)std::max(kind, 0)};
		VkDeviceMemory m = VK_NULL_HANDLE;
		good(vkAllocateMemory(dev, &a, nullptr, &m), "reservar memória");
		return m;
	}
	Buffer buffer(VkDeviceSize size, VkBufferUsageFlags use) {
		Buffer b;
		b.size = size;
		VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
		c.size = size;
		c.usage = use;
		if (!good(vkCreateBuffer(dev, &c, nullptr, &b.buffer), "criar área de dados")) return b;
		VkMemoryRequirements need;
		vkGetBufferMemoryRequirements(dev, b.buffer, &need);
		b.memory = reserve(need, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
		vkBindBufferMemory(dev, b.buffer, b.memory, 0);
		void* p = nullptr;
		good(vkMapMemory(dev, b.memory, 0, VK_WHOLE_SIZE, 0, &p), "abrir memória");
		b.at = (uint8_t*)p;
		return b;
	}
	void erase(Buffer& b) {
		if (b.buffer) vkDestroyBuffer(dev, b.buffer, nullptr);
		if (b.memory) vkFreeMemory(dev, b.memory, nullptr);
		b = {};
	}
	void erase(Image& i) {
		if (i.view) vkDestroyImageView(dev, i.view, nullptr);
		if (i.image) vkDestroyImage(dev, i.image, nullptr);
		if (i.memory) vkFreeMemory(dev, i.memory, nullptr);
		i = {};
	}
	Slice put(const void* p, size_t n) {
		auto& store = turns[now].store;
		const VkDeviceSize step = 256;
		if (store.empty() || store.back().used + n > store.back().size)
			store.push_back(buffer(std::max<VkDeviceSize>(4 << 20, (n + step) * 2), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT));
		Buffer& b = store.back();
		if (!b.at) return {};
		Slice s{b.buffer, b.used, n};
		memcpy(b.at + b.used, p, n);
		b.used = (b.used + n + step - 1) / step * step;
		return s;
	}

	static void move(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to, VkImageAspectFlags part = VK_IMAGE_ASPECT_COLOR_BIT) {
		VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
		b.srcStageMask = b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
		b.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
		b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
		b.oldLayout = from;
		b.newLayout = to;
		b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		b.image = image;
		b.subresourceRange = {part, 0, 1, 0, 1};
		VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
		d.imageMemoryBarrierCount = 1;
		d.pImageMemoryBarriers = &b;
		vkCmdPipelineBarrier2(cmd, &d);
	}
	void settle() {
		VkMemoryBarrier2 b{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
		b.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
		b.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
		b.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT;
		b.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
			VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_TRANSFER_READ_BIT;
		VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
		d.memoryBarrierCount = 1;
		d.pMemoryBarriers = &b;
		vkCmdPipelineBarrier2(turns[now].cmd, &d);
	}
	void once(const std::function<void(VkCommandBuffer)>& f) {
		VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
		VkCommandBuffer cmd = VK_NULL_HANDLE;
		if (!good(vkAllocateCommandBuffers(dev, &a, &cmd), "preparar envio")) return;
		VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
		vkBeginCommandBuffer(cmd, &b);
		f(cmd);
		vkEndCommandBuffer(cmd);
		VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};
		s.commandBufferCount = 1;
		s.pCommandBuffers = &cmd;
		good(vkQueueSubmit(queue, 1, &s, VK_NULL_HANDLE), "enviar imagem");
		vkQueueWaitIdle(queue);
		vkFreeCommandBuffers(dev, pool, 1, &cmd);
	}

	Image image(int w, int h, VkFormat f, VkImageUsageFlags use, VkImageAspectFlags part = VK_IMAGE_ASPECT_COLOR_BIT) {
		Image i;
		i.w = w;
		i.h = h;
		VkImageCreateInfo c{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
		c.imageType = VK_IMAGE_TYPE_2D;
		c.format = f;
		c.extent = {(uint32_t)w, (uint32_t)h, 1};
		c.mipLevels = c.arrayLayers = 1;
		c.samples = VK_SAMPLE_COUNT_1_BIT;
		c.usage = use;
		if (!good(vkCreateImage(dev, &c, nullptr, &i.image), "criar imagem")) return i;
		VkMemoryRequirements need;
		vkGetImageMemoryRequirements(dev, i.image, &need);
		i.memory = reserve(need, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		good(vkBindImageMemory(dev, i.image, i.memory, 0), "guardar imagem");
		i.view = view(i.image, f, part);
		return i;
	}
	VkImageView view(VkImage image, VkFormat f, VkImageAspectFlags part = VK_IMAGE_ASPECT_COLOR_BIT) {
		VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
		v.image = image;
		v.viewType = VK_IMAGE_VIEW_TYPE_2D;
		v.format = f;
		v.subresourceRange = {part, 0, 1, 0, 1};
		VkImageView o = VK_NULL_HANDLE;
		good(vkCreateImageView(dev, &v, nullptr, &o), "abrir imagem");
		return o;
	}

	bool pick(std::string& why) {
		uint32_t n = 0;
		vkEnumeratePhysicalDevices(inst, &n, nullptr);
		std::vector<VkPhysicalDevice> all(n);
		vkEnumeratePhysicalDevices(inst, &n, all.data());
		int best = -1;
		for (auto g : all) {
			VkPhysicalDeviceProperties p;
			vkGetPhysicalDeviceProperties(g, &p);
			if (p.apiVersion < VK_API_VERSION_1_3) continue;
			uint32_t m = 0;
			vkEnumerateDeviceExtensionProperties(g, nullptr, &m, nullptr);
			std::vector<VkExtensionProperties> ext(m);
			vkEnumerateDeviceExtensionProperties(g, nullptr, &m, ext.data());
			auto has = [&](const char* name) { return std::any_of(ext.begin(), ext.end(), [&](auto& e) { return !strcmp(e.extensionName, name); }); };
			if (!has(VK_KHR_SWAPCHAIN_EXTENSION_NAME) || !has(VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME)) continue;
			VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
			VkPhysicalDeviceFeatures2 f{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f13};
			vkGetPhysicalDeviceFeatures2(g, &f);
			if (!f13.dynamicRendering || !f13.synchronization2) continue;
			vkGetPhysicalDeviceQueueFamilyProperties(g, &m, nullptr);
			std::vector<VkQueueFamilyProperties> q(m);
			vkGetPhysicalDeviceQueueFamilyProperties(g, &m, q.data());
			for (uint32_t i = 0; i < m; i++) {
				VkBool32 shows = VK_FALSE;
				vkGetPhysicalDeviceSurfaceSupportKHR(g, i, surface, &shows);
				if (!(q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !shows) continue;
				int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
				if (score <= best) break;
				best = score;
				gpu = g;
				props = p;
				family = i;
				break;
			}
		}
		if (best < 0) why = "nenhuma placa com Vulkan 1.3";
		return best >= 0;
	}

	bool slow() const override { return props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU; }

	bool init(bool, std::string& error) override {
		auto find = (PFN_vkGetInstanceProcAddr)sistema::vk_start();
		if (!find) { error = "este computador não tem Vulkan"; return false; }
#define X(n) n = (PFN_##n)find(VK_NULL_HANDLE, #n);
		VK_FIRST(X)
#undef X
		uint32_t version = 0;
		if (!vkEnumerateInstanceVersion || !vkCreateInstance || vkEnumerateInstanceVersion(&version) < 0 || version < VK_API_VERSION_1_3) { error = "Vulkan antigo demais"; return false; }
		VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "A Lenda de Aurora", 1, "Aurora", 1, VK_API_VERSION_1_3};
		const char* ext[] = {VK_KHR_SURFACE_EXTENSION_NAME, sistema::vk_extension()};
		VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
		ic.pApplicationInfo = &app;
		ic.enabledExtensionCount = 2;
		ic.ppEnabledExtensionNames = ext;
		if (vkCreateInstance(&ic, nullptr, &inst) < 0) { inst = VK_NULL_HANDLE; error = "o Vulkan não iniciou"; return false; }
#define X(n) if (!(n = (PFN_##n)find(inst, #n))) { error = "falta " #n; return false; }
		VK_INSTANCE(X)
#undef X
		surface = (VkSurfaceKHR)sistema::vk_surface((void*)find, inst);
		if (!surface) { error = "o Vulkan não abriu a janela"; return false; }
		if (!pick(error)) return false;
		vkGetPhysicalDeviceMemoryProperties(gpu, &memories);

		float first = 1;
		VkDeviceQueueCreateInfo qc{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, family, 1, &first};
		VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
		f13.dynamicRendering = f13.synchronization2 = VK_TRUE;
		const char* dext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};
		VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f13};
		dc.queueCreateInfoCount = 1;
		dc.pQueueCreateInfos = &qc;
		dc.enabledExtensionCount = 2;
		dc.ppEnabledExtensionNames = dext;
		if (vkCreateDevice(gpu, &dc, nullptr, &dev) < 0) { dev = VK_NULL_HANDLE; error = "a placa recusou o Vulkan"; return false; }
#define X(n) if (!(n = (PFN_##n)vkGetDeviceProcAddr(dev, #n))) { error = "falta " #n; return false; }
		VK_DEVICE(X)
#undef X
		vkGetDeviceQueue(dev, family, 0, &queue);
		return tools(error) && shaders(error) && surface_format(error);
	}

	bool tools(std::string& error) {
		VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
		bool ok = vkCreateCommandPool(dev, &pc, nullptr, &pool) >= 0;
		for (Turn& t : turns) {
			VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
			VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
			VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
			ok = ok && vkAllocateCommandBuffers(dev, &a, &t.cmd) >= 0 && vkCreateFence(dev, &fc, nullptr, &t.done) >= 0 && vkCreateSemaphore(dev, &sc, nullptr, &t.ready) >= 0;
		}
		for (int i = 0; i < 4; i++) {
			VkSamplerCreateInfo c{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
			c.magFilter = c.minFilter = i < 2 ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
			c.addressModeU = c.addressModeV = c.addressModeW = i % 2 ? VK_SAMPLER_ADDRESS_MODE_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			ok = ok && vkCreateSampler(dev, &c, nullptr, &samplers[i]) >= 0;
		}
		std::vector<VkDescriptorSetLayoutBinding> b;
		for (uint32_t i = 0; i < SLOTS; i++) b.push_back({i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
		for (uint32_t i = 0; i < BLOCKS; i++) b.push_back({SLOTS + i, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
		VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR, (uint32_t)b.size(), b.data()};
		ok = ok && vkCreateDescriptorSetLayout(dev, &lc, nullptr, &set_layout) >= 0;
		VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &set_layout};
		ok = ok && vkCreatePipelineLayout(dev, &pl, nullptr, &pipe_layout) >= 0;
		if (!ok) error = "o Vulkan não montou as ferramentas de desenho";
		return ok;
	}

	bool shaders(std::string& error) override {
		std::map<std::string, VkShaderModule> fresh;
		bool ok = true;
		auto add = [&](const std::string& name) {
			if (fresh.count(name)) return;
			std::string code = read_asset("shaders/" + name + ".spv");
			std::vector<uint32_t> words((code.size() + 3) / 4);
			memcpy(words.data(), code.data(), code.size());
			VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, words.size() * 4, words.data()};
			VkShaderModule m = VK_NULL_HANDLE;
			if (words.empty() || vkCreateShaderModule(dev, &c, nullptr, &m) < 0) { error += "shaders/" + name + ".spv não abriu\n"; ok = false; return; }
			fresh[name] = m;
		};
		for (auto& p : PROGRAMS) { add(p.name); add(p.vertex); }
		if (ok) {
			vkDeviceWaitIdle(dev);
			std::swap(modules, fresh);
			for (auto& [k, p] : pipes) vkDestroyPipeline(dev, p, nullptr);
			pipes.clear();
			bound = VK_NULL_HANDLE;
		}
		for (auto& [n, m] : fresh) vkDestroyShaderModule(dev, m, nullptr);
		return ok;
	}

	bool surface_format(std::string& error) {
		uint32_t n = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, nullptr);
		std::vector<VkSurfaceFormatKHR> all(n);
		vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, all.data());
		for (auto& f : all)
			if ((f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chain_format = f.format; return true; }
		error = "a janela não aceita as cores do jogo";
		return false;
	}

	std::string card() const override {
		return std::string(props.deviceName) + format(", Vulkan %d.%d.%d", VK_API_VERSION_MAJOR(props.apiVersion), VK_API_VERSION_MINOR(props.apiVersion), VK_API_VERSION_PATCH(props.apiVersion));
	}

	void drop_chain() {
		for (auto v : chain_views) vkDestroyImageView(dev, v, nullptr);
		for (auto s : chain_done) vkDestroySemaphore(dev, s, nullptr);
		chain_views.clear();
		chain_done.clear();
		chain_images.clear();
	}
	bool make_chain(bool vsync) {
		vkDeviceWaitIdle(dev);
		VkSurfaceCapabilitiesKHR cap;
		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &cap) < 0 || cap.currentExtent.width == 0 || cap.currentExtent.height == 0) return false;
		uint32_t n = 0;
		vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &n, nullptr);
		std::vector<VkPresentModeKHR> modes(n);
		vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, surface, &n, modes.data());
		VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
		if (!vsync)
			for (auto want : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR})
				if (mode == VK_PRESENT_MODE_FIFO_KHR && std::count(modes.begin(), modes.end(), want)) mode = want;
		VkSwapchainCreateInfoKHR c{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
		c.surface = surface;
		c.minImageCount = cap.minImageCount + 1;
		if (cap.maxImageCount) c.minImageCount = std::min(c.minImageCount, cap.maxImageCount);
		c.imageFormat = chain_format;
		c.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		c.imageExtent = cap.currentExtent;
		c.imageArrayLayers = 1;
		c.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		c.preTransform = cap.currentTransform;
		c.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		c.presentMode = mode;
		c.clipped = VK_TRUE;
		c.oldSwapchain = chain;
		VkSwapchainKHR fresh = VK_NULL_HANDLE;
		if (!good(vkCreateSwapchainKHR(dev, &c, nullptr, &fresh), "criar a tela")) return false;
		drop_chain();
		if (chain) vkDestroySwapchainKHR(dev, chain, nullptr);
		chain = fresh;
		chain_size = cap.currentExtent;
		vkGetSwapchainImagesKHR(dev, chain, &n, nullptr);
		chain_images.resize(n);
		vkGetSwapchainImagesKHR(dev, chain, &n, chain_images.data());
		for (auto i : chain_images) {
			chain_views.push_back(view(i, chain_format));
			VkSemaphoreCreateInfo sc{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
			VkSemaphore s = VK_NULL_HANDLE;
			vkCreateSemaphore(dev, &sc, nullptr, &s);
			chain_done.push_back(s);
		}
		chain_vsync = vsync;
		chain_old = false;
		return true;
	}

	unsigned texture(int w, int h, Format f, const void* px) override {
		Image i = image(w, h, WIDE[f], VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
		if (!i.image) return 0;
		i.layout = READ;
		const size_t each = f == RGBA16F ? 8 : f == R8 ? 1 : 4, bytes = size_t(w) * h * each;
		Buffer b;
		if (px) {
			b = buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
			if (b.at) memcpy(b.at, px, bytes);
		}
		once([&](VkCommandBuffer cmd) {
			move(cmd, i.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
			if (px) copy(cmd, b.buffer, 0, i.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, w, h);
			move(cmd, i.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, READ);
		});
		erase(b);
		images[next_id] = i;
		return next_id++;
	}
	static void copy(VkCommandBuffer cmd, VkBuffer from, VkDeviceSize at, VkImage to, VkImageLayout layout, int w, int h) {
		VkBufferImageCopy c{};
		c.bufferOffset = at;
		c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		c.imageExtent = {(uint32_t)w, (uint32_t)h, 1};
		vkCmdCopyBufferToImage(cmd, from, to, layout, 1, &c);
	}
	void refresh(unsigned id, int w, int h, const void* px) override {
		auto it = images.find(id);
		if (it == images.end()) return;
		begin();
		rest();
		Slice s = put(px, size_t(w) * h * 4);
		VkCommandBuffer cmd = turns[now].cmd;
		move(cmd, it->second.image, it->second.layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		copy(cmd, s.buffer, s.from, it->second.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, w, h);
		move(cmd, it->second.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, it->second.layout);
	}
	void forget(unsigned id) override {
		auto it = images.find(id);
		if (it == images.end()) return;
		for (auto& s : seen) if (s.id == id) { s.id = 0; slots_new = true; }
		turns[recording ? now : (now + LATE - 1) % LATE].trash.push_back(it->second);
		images.erase(it);
	}
	void target(Target& t, int w, int h, Format f, int count, bool depth) override {
		if (t.w == w && t.h == h) return;
		if (t.w) {
			for (int i = 0; i < t.count; i++) forget(t.tex[i]);
			if (t.depth) forget(t.depth);
		}
		t = {};
		t.w = w;
		t.h = h;
		t.count = count;
		t.format = f;
		for (int i = 0; i < count; i++) {
			Image x = image(w, h, WIDE[f], VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
			x.layout = OPEN;
			once([&](VkCommandBuffer cmd) { move(cmd, x.image, VK_IMAGE_LAYOUT_UNDEFINED, OPEN); });
			images[t.tex[i] = next_id++] = x;
		}
		if (depth) {
			Image x = image(w, h, DEEP, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
			x.layout = OPEN;
			once([&](VkCommandBuffer cmd) { move(cmd, x.image, VK_IMAGE_LAYOUT_UNDEFINED, OPEN, VK_IMAGE_ASPECT_DEPTH_BIT); });
			images[t.depth = next_id++] = x;
		}
	}

	void begin() override {
		if (recording) return;
		Turn& t = turns[now];
		good(vkWaitForFences(dev, 1, &t.done, VK_TRUE, 2000000000ull), "esperar o quadro");
		for (auto& i : t.trash) erase(i);
		t.trash.clear();
		if (t.store.size() > 1) {
			VkDeviceSize all = 0;
			for (auto& b : t.store) { all += b.size; erase(b); }
			t.store.clear();
			t.store.push_back(buffer(all, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT));
		}
		for (auto& b : t.store) b.used = 0;
		vkResetCommandBuffer(t.cmd, 0);
		VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
		good(vkBeginCommandBuffer(t.cmd, &b), "abrir o quadro");
		recording = true;
		drawing = acquired = false;
		aimed = {};
		bound = VK_NULL_HANDLE;
		bound_vertices = VK_NULL_HANDLE;
		slots_new = true;
		for (int i = 0; i < BLOCKS; i++) block_new[i] = !blocks[i].empty();
	}

	void uniform(int slot, const void* p, size_t n) override {
		blocks[slot].assign((const uint8_t*)p, (const uint8_t*)p + n);
		block_new[slot] = true;
	}

	bool pending() const { return aimed.wipe[0] || aimed.wipe[1] || aimed.wipe[2]; }
	void rest() {
		if (!drawing && pending()) start();
		if (!drawing) return;
		vkCmdEndRendering(turns[now].cmd);
		drawing = false;
		settle();
	}
	void start() {
		if (drawing || aimed.none) return;
		VkRenderingAttachmentInfo a[3], d{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
		for (int i = 0; i < aimed.count; i++) {
			a[i] = {VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
			a[i].imageView = aimed.view[i];
			a[i].imageLayout = aimed.window ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : OPEN;
			a[i].loadOp = aimed.wipe[i] ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
			a[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			a[i].clearValue.color = aimed.color[i];
			aimed.wipe[i] = false;
		}
		VkRenderingInfo r{VK_STRUCTURE_TYPE_RENDERING_INFO};
		r.renderArea.extent = {(uint32_t)aimed.w, (uint32_t)aimed.h};
		r.layerCount = 1;
		r.colorAttachmentCount = aimed.count;
		r.pColorAttachments = a;
		if (aimed.depth) {
			d.imageView = aimed.depth;
			d.imageLayout = OPEN;
			d.loadOp = aimed.wipe_depth ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
			d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			d.clearValue.depthStencil = {1, 0};
			aimed.wipe_depth = false;
			r.pDepthAttachment = &d;
		}
		VkCommandBuffer cmd = turns[now].cmd;
		vkCmdBeginRendering(cmd, &r);
		vkCmdSetViewport(cmd, 0, 1, &aimed.port);
		VkRect2D all{{0, 0}, r.renderArea.extent};
		vkCmdSetScissor(cmd, 0, 1, &all);
		vkCmdSetDepthTestEnable(cmd, deep);
		vkCmdSetDepthWriteEnable(cmd, deep);
		drawing = true;
	}
	void aim(const Target& t) override {
		begin();
		rest();
		aimed = {};
		aimed.none = false;
		for (int i = 0; i < t.count; i++) aimed.view[i] = images[t.tex[i]].view;
		if (t.depth) aimed.depth = images[t.depth].view;
		aimed.w = t.w;
		aimed.h = t.h;
		aimed.count = t.count;
		aimed.format = t.format;
		aimed.port = {0, 0, (float)t.w, (float)t.h, 0, 1};
	}
	void wipe(int i, Col c) override {
		if (drawing) rest();
		aimed.wipe[i] = true;
		aimed.color[i] = {{c.r, c.g, c.b, c.a}};
	}
	void mix(Mix m) override { mixed = m; }
	void depth(bool on) override {
		if (deep == on) return;
		rest();
		deep = on;
		aimed.wipe_depth = on;
	}
	void see(int slot, unsigned id, Sampler s) override {
		if (seen[slot].id == id && seen[slot].s == s) return;
		seen[slot].id = id;
		seen[slot].s = s;
		slots_new = true;
	}
	void load(Shape s, const void* p, size_t n) override {
		begin();
		loaded[s] = put(p, n);
	}

	VkPipeline pipe(Shape s, const char* program) {
		int kind = aimed.window ? 9 : aimed.format;
		auto key = std::make_tuple(std::string(program), kind, aimed.count, aimed.depth ? 1 : 0, (int)mixed);
		auto it = pipes.find(key);
		if (it != pipes.end()) return it->second;
		const Program* from = nullptr;
		for (auto& p : PROGRAMS) if (!strcmp(p.name, program)) from = &p;
		if (!from) return VK_NULL_HANDLE;
		VkPipelineShaderStageCreateInfo stage[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
		stage[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
		stage[0].module = modules[from->vertex];
		stage[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		stage[1].module = modules[from->name];
		stage[0].pName = stage[1].pName = "main";

		VkVertexInputBindingDescription bind{0, s == GLASS ? (uint32_t)sizeof(Glass) : (uint32_t)sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
		VkVertexInputAttributeDescription at[4] = {
			{0, 0, s == GLASS ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R32G32_SFLOAT, 0},
			{1, 0, VK_FORMAT_R32G32_SFLOAT, s == GLASS ? (uint32_t)offsetof(Glass, uv) : (uint32_t)offsetof(Vertex, uv)},
			{2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, s == GLASS ? (uint32_t)offsetof(Glass, color) : (uint32_t)offsetof(Vertex, color)},
			{3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, s == GLASS ? (uint32_t)offsetof(Glass, fx) : (uint32_t)offsetof(Vertex, fx)}};
		VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
		if (s != WHOLE) {
			vi.vertexBindingDescriptionCount = 1;
			vi.pVertexBindingDescriptions = &bind;
			vi.vertexAttributeDescriptionCount = 4;
			vi.pVertexAttributeDescriptions = at;
		}
		VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
		VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
		vp.viewportCount = vp.scissorCount = 1;
		VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
		rs.polygonMode = VK_POLYGON_MODE_FILL;
		rs.cullMode = VK_CULL_MODE_NONE;
		rs.lineWidth = 1;
		VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
		ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
		ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
		VkPipelineColorBlendAttachmentState mix{};
		mix.colorWriteMask = 15;
		if (mixed != NONE) {
			mix.blendEnable = VK_TRUE;
			mix.colorBlendOp = mix.alphaBlendOp = mixed == MAX ? VK_BLEND_OP_MAX : VK_BLEND_OP_ADD;
			mix.srcColorBlendFactor = mixed == ALPHA ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
			mix.dstColorBlendFactor = mixed == ALPHA || mixed == PRE ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
			mix.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			mix.dstAlphaBlendFactor = mix.dstColorBlendFactor;
		}
		VkPipelineColorBlendAttachmentState mixes[3] = {mix, mix, mix};
		VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
		cb.attachmentCount = aimed.count;
		cb.pAttachments = mixes;
		const VkDynamicState live[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE};
		VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 4, live};
		VkFormat out = aimed.window ? chain_format : WIDE[aimed.format], outs[3] = {out, out, out};
		VkPipelineRenderingCreateInfo rc{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
		rc.colorAttachmentCount = aimed.count;
		rc.pColorAttachmentFormats = outs;
		rc.depthAttachmentFormat = aimed.depth ? DEEP : VK_FORMAT_UNDEFINED;
		VkGraphicsPipelineCreateInfo c{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rc};
		c.stageCount = 2;
		c.pStages = stage;
		c.pVertexInputState = &vi;
		c.pInputAssemblyState = &ia;
		c.pViewportState = &vp;
		c.pRasterizationState = &rs;
		c.pMultisampleState = &ms;
		c.pDepthStencilState = &ds;
		c.pColorBlendState = &cb;
		c.pDynamicState = &dy;
		c.layout = pipe_layout;
		VkPipeline p = VK_NULL_HANDLE;
		good(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &c, nullptr, &p), program);
		return pipes[key] = p;
	}

	void draw(Shape s, const char* program, int from, int count) override {
		if (aimed.none) return;
		start();
		VkCommandBuffer cmd = turns[now].cmd;
		VkPipeline p = pipe(s, program);
		if (!p) return;
		if (p != bound) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, bound = p);
		VkWriteDescriptorSet w[SLOTS + BLOCKS];
		VkDescriptorImageInfo im[SLOTS];
		VkDescriptorBufferInfo bu[BLOCKS];
		uint32_t n = 0;
		if (slots_new)
			for (int i = 0; i < SLOTS; i++) {
				auto it = images.find(seen[i].id);
				if (it == images.end()) continue;
				im[i] = {samplers[seen[i].s], it->second.view, it->second.layout};
				w[n] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, VK_NULL_HANDLE, (uint32_t)i, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &im[i], nullptr, nullptr};
				n++;
			}
		for (int i = 0; i < BLOCKS; i++) {
			if (!block_new[i]) continue;
			block_at[i] = put(blocks[i].data(), blocks[i].size());
			block_new[i] = false;
			bu[i] = {block_at[i].buffer, block_at[i].from, block_at[i].size};
			w[n] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, VK_NULL_HANDLE, (uint32_t)(SLOTS + i), 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bu[i], nullptr};
			n++;
		}
		slots_new = false;
		if (n) vkCmdPushDescriptorSetKHR(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_layout, 0, n, w);
		if (s != WHOLE) {
			const Slice& v = loaded[s];
			if (!v.buffer) return;
			if (v.buffer != bound_vertices || v.from != bound_from) vkCmdBindVertexBuffers(cmd, 0, 1, &v.buffer, &v.from);
			bound_vertices = v.buffer;
			bound_from = v.from;
		}
		vkCmdDraw(cmd, count, 1, from, 0);
	}

	float window(int w, int h, Rect r) override {
		begin();
		rest();
		aimed = {};
		if (w != (int)chain_size.width || h != (int)chain_size.height) chain_old = true;
		if (chain_old && !make_chain(chain_vsync)) return 1;
		VkResult got = vkAcquireNextImageKHR(dev, chain, 1000000000ull, turns[now].ready, VK_NULL_HANDLE, &chain_at);
		if (got == VK_ERROR_OUT_OF_DATE_KHR && make_chain(chain_vsync)) got = vkAcquireNextImageKHR(dev, chain, 1000000000ull, turns[now].ready, VK_NULL_HANDLE, &chain_at);
		if (got != VK_SUCCESS && got != VK_SUBOPTIMAL_KHR) { chain_old = true; return 1; }
		acquired = true;
		move(turns[now].cmd, chain_images[chain_at], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		aimed.none = false;
		aimed.window = true;
		aimed.view[0] = chain_views[chain_at];
		aimed.w = (int)chain_size.width;
		aimed.h = (int)chain_size.height;
		aimed.count = 1;
		aimed.port = {r.x, r.y, r.w, r.h, 0, 1};
		wipe(0, {0, 0, 0, 1});
		return 1;
	}

	void submit(bool shown) {
		Turn& t = turns[now];
		good(vkEndCommandBuffer(t.cmd), "fechar o quadro");
		vkResetFences(dev, 1, &t.done);
		VkPipelineStageFlags stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
		VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};
		s.commandBufferCount = 1;
		s.pCommandBuffers = &t.cmd;
		if (shown) {
			s.waitSemaphoreCount = s.signalSemaphoreCount = 1;
			s.pWaitSemaphores = &t.ready;
			s.pWaitDstStageMask = &stage;
			s.pSignalSemaphores = &chain_done[chain_at];
		}
		good(vkQueueSubmit(queue, 1, &s, t.done), "enviar o quadro");
		recording = false;
		now = (now + 1) % LATE;
	}
	void present(bool vsync) override {
		if (!recording) return;
		rest();
		bool shown = acquired;
		if (shown) move(turns[now].cmd, chain_images[chain_at], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
		submit(shown);
		if (shown) {
			VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
			p.waitSemaphoreCount = p.swapchainCount = 1;
			p.pWaitSemaphores = &chain_done[chain_at];
			p.pSwapchains = &chain;
			p.pImageIndices = &chain_at;
			VkResult r = vkQueuePresentKHR(queue, &p);
			if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) chain_old = true;
			else good(r, "mostrar o quadro");
		}
		acquired = false;
		if (vsync != chain_vsync) { chain_vsync = vsync; chain_old = true; }
	}

	std::vector<uint8_t> read(const Target& t) override {
		begin();
		rest();
		aimed = {};
		std::vector<uint8_t> px(size_t(t.w) * t.h * 4);
		Buffer b = buffer(px.size(), VK_BUFFER_USAGE_TRANSFER_DST_BIT);
		VkBufferImageCopy c{};
		c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		c.imageExtent = {(uint32_t)t.w, (uint32_t)t.h, 1};
		vkCmdCopyImageToBuffer(turns[now].cmd, images[t.tex[0]].image, OPEN, b.buffer, 1, &c);
		submit(false);
		vkQueueWaitIdle(queue);
		if (b.at) memcpy(px.data(), b.at, px.size());
		erase(b);
		return px;
	}

	void close() override {
		if (dev) {
			vkDeviceWaitIdle(dev);
			drop_chain();
			if (chain) vkDestroySwapchainKHR(dev, chain, nullptr);
			for (auto& [id, i] : images) erase(i);
			for (Turn& t : turns) {
				for (auto& i : t.trash) erase(i);
				for (auto& b : t.store) erase(b);
				if (t.done) vkDestroyFence(dev, t.done, nullptr);
				if (t.ready) vkDestroySemaphore(dev, t.ready, nullptr);
			}
			for (auto& [k, p] : pipes) vkDestroyPipeline(dev, p, nullptr);
			for (auto& [n, m] : modules) vkDestroyShaderModule(dev, m, nullptr);
			for (auto s : samplers) if (s) vkDestroySampler(dev, s, nullptr);
			if (pipe_layout) vkDestroyPipelineLayout(dev, pipe_layout, nullptr);
			if (set_layout) vkDestroyDescriptorSetLayout(dev, set_layout, nullptr);
			if (pool) vkDestroyCommandPool(dev, pool, nullptr);
			vkDestroyDevice(dev, nullptr);
			images.clear();
			pipes.clear();
			modules.clear();
		}
		if (surface) vkDestroySurfaceKHR(inst, surface, nullptr);
		if (inst) vkDestroyInstance(inst, nullptr);
		sistema::vk_stop();
		dev = VK_NULL_HANDLE;
		surface = VK_NULL_HANDLE;
		inst = VK_NULL_HANDLE;
		chain = VK_NULL_HANDLE;
	}
};
}
std::unique_ptr<Motor> vulkan() { return std::make_unique<Vulkan>(); }
}
