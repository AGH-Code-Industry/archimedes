#include "app.h"

#include <chrono>
#include <execution>
#include <print>

#include <archimedes/Camera.h>
#include <archimedes/Ecs.h>
#include <archimedes/Gfx.h>
#include <archimedes/Scene.h>
#include <archimedes/Text.h>
#include <archimedes/gfx/Texture.h>
#include <archimedes/scene/Components.h>
#include <unicase.h>
#include <unictype.h>
#include <unilbrk.h>
#include <unistr.h>

using namespace arch;

struct Vertex {
	float3 position{};
	float2 texCoords{};
};

// default vertices for particles (makes rotating easier)
std::vector<Vertex>& defaultVertices() {
	static std::vector<Vertex> value{
		{  { 0.5f, -0.5f, 0.f }, { 0.f, 0.f } },
		{ { -0.5f, -0.5f, 0.f }, { 1.f, 0.f } },
		{	  { 0.5f, 0.5f, 0.f }, { 0.f, 1.f } },
		{  { -0.5f, 0.5f, 0.f }, { 1.f, 1.f } },
	};
	return value;
}

// default indices
std::vector<u32>& defaultIndices() {
	static std::vector<u32> value{ 0, 1, 2, 2, 1, 3 };
	return value;
}

Ref<asset::mesh::Mesh> defaultMesh() {
	auto bufferManager = gfx::Renderer::getCurrent()->getBufferManager();
	return asset::mesh::Mesh::create(
		bufferManager->createVertexBuffer(std::span(defaultVertices())),
		bufferManager->createIndexBuffer(defaultIndices())
	);
}

Ref<gfx::Texture> loadTexture(std::string_view filename, gfx::TextureFilterMode filterMode) {
	auto renderer = gfx::Renderer::getCurrent();

	int ignored;
	int width;
	int height;
	stbi_set_flip_vertically_on_load(false);
	// load texture from file
	u8* loadedTextureData = stbi_load(filename.data(), &width, &height, &ignored, STBI_rgb_alpha);

	if (!loadedTextureData) {
		log::error("{}: file '{}' not found", __func__, filename);
		throw std::runtime_error(std::format("{}: file '{}' not found", __func__, filename));
	}

	auto textureData = std::vector<Color>(width * height);
	// copy the texture and normalize RBGA
	std::for_each(
		std::execution::par_unseq,
		textureData.begin(),
		textureData.end(),
		[begin = textureData.data(), &loadedTextureData](Color& color) {
			const auto i = &color - begin;
			color.r = loadedTextureData[4 * i + 0] / 255.f;
			color.g = loadedTextureData[4 * i + 1] / 255.f;
			color.b = loadedTextureData[4 * i + 2] / 255.f;
			color.a = loadedTextureData[4 * i + 3] / 255.f;
		}
	);
	std::ranges::reverse(textureData);
	stbi_image_free(loadedTextureData);

	return renderer->getTextureManager()->createTexture2D(
		width,
		height,
		textureData.data(),
		gfx::GraphicsFormat::rgba32f,
		gfx::TextureWrapMode::repeat,
		filterMode
	);
}

struct BoundBox {
	float size;
};

constexpr std::string_view fontName = "Arial";
constexpr std::u32string_view actualLoremIpsum =
	U"Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et "
	U"dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex "
	U"ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat "
	U"nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit "
	U"anim id est laborum.";
constexpr std::u32string_view archimedesWithWordBreaks =
	U"a\u{200b}r\u{200b}c\u{200b}h\u{200b}i\u{200b}m\u{200b}e\u{200b}d\u{200b}e\u{200b}s";
constexpr std::u32string_view loremIpsum = archimedesWithWordBreaks;

static std::u32string tekst{};

void TestApp::init() {
	auto scene = createRef<Scene>();
	scene::SceneManager::get()->changeScene(scene);

	auto&& fontDB = font::FontDB::get();
	auto& face = fontDB[fontName]->regular()->assure();

	auto& window = *gfx::Renderer::getCurrent()->getWindow();

	auto& camera = scene->domain().global<Camera>();

	float fontSize = 0.1f;
	float boxSize = 10 * 15.f;
	{ // bounding box

		auto texture = loadTexture("box.png", gfx::TextureFilterMode::nearest);

		auto e = scene->newEntity();
		auto& box = e.addComponent<BoundBox>(boxSize);
		auto&& t = e.addComponent<scene::components::TransformComponent>({
			{ -500.f, 200, 0.f },
			{ 0.f, 0.f, 0.f, 0.f },
			{ box.size * 2, 10000.f, 0.f }
		   });

		auto mesh = defaultMesh();
		auto pipeline = gfx::Renderer::getCurrent()->getPipelineManager()->create(
			{ .vertexShaderPath = "shaders/vertex_default.glsl",
			  .fragmentShaderPath = "shaders/fragment_default.glsl",
			  .textures = { texture },
			  .buffers = { camera.buffer() } }
		);
		auto&& c = e.addComponent<scene::components::MeshComponent>(mesh, pipeline);
	}

	{ // text
		auto e = scene->newEntity();
		auto&& t = e.addComponent<scene::components::TransformComponent>({
			{ -500.f, window.size().y / 2 - 100.f, 0.f },
			{ 0.f, 0.f, 0.f, 1.f },
			{ fontSize, fontSize, 0.f }
		});
		text::TextBuilder textBuilder;
		auto&& c = e.addComponent<scene::components::MeshComponent>(
			textBuilder.face(face).text(tekst).lineWidth(boxSize / fontSize).build(camera)
		);
		e.addComponent(textBuilder._processText());
	}
}

void TestApp::update() {
	auto& scene = *scene::SceneManager::get()->currentScene();
	auto& camera = scene.domain().global<Camera>();
	if (input::Keyboard::esc.pressed()) {
		throw 0;
	}

	if (input::Mouse::scroll.y() > 0) {
		camera.zoomIn(1.1);
	} else if (input::Mouse::scroll.y() < 0) {
		camera.zoomOut(1.1);
	}

	bool recomputeText = false;

	if (input::Keyboard::arrowUp.down()) {
		auto&& [textTransform] =
			scene.domain().view<scene::components::TransformComponent>(exclude<BoundBox>).comps().front();
		textTransform.scale.x += .25;
		textTransform.scale.y += .25;
		recomputeText = true;
	}
	if (input::Keyboard::arrowDown.down()) {
		auto&& [textTransform] =
			scene.domain().view<scene::components::TransformComponent>(exclude<BoundBox>).comps().front();
		textTransform.scale.x -= .25;
		textTransform.scale.y -= .25;
		recomputeText = true;
	}

	if (input::Keyboard::arrowRight.down()) {
		auto&& [box, t] = scene.domain().view<BoundBox, scene::components::TransformComponent>().comps().front();
		box.size += 1;
		t.scale.x = box.size * 2;
		recomputeText = true;
	}
	if (input::Keyboard::arrowLeft.down()) {
		auto&& [box, t] = scene.domain().view<BoundBox, scene::components::TransformComponent>().comps().front();
		box.size -= 1;
		t.scale.x = box.size * 2;
		recomputeText = true;
	}

	auto keyCodes = std::vector<int>();

	keyCodes.append_range(std::views::iota('A', 'Z' + 1));
	keyCodes.append_range(std::views::iota('0', '9' + 1));
	keyCodes.push_back(' ');

	for (auto& keyCode : keyCodes) {
		auto& key = input::Key::get(keyCode);
		if (key.repeat() || key.pressed()) {
			recomputeText = true;

			auto character = uc_tolower(keyCode);
			auto toggleCase = [&] {
				character = uc_is_upper(character) ? uc_tolower(character) : uc_toupper(character);
			};

			if (key.shift()) {
				toggleCase();
			}
			if (key.capsLock()) {
				toggleCase();
			}

			tekst += character;
		}
	}

	if (input::Keyboard::backspace.repeat() || input::Keyboard::backspace.pressed()) {
		recomputeText = true;
		tekst.pop_back();
	}

	if (recomputeText) {
		auto&& fontDB = font::FontDB::get();
		auto& face = fontDB[fontName]->regular()->assure();

		auto&& [box] = scene.domain().view<BoundBox>().comps().front();

		auto&& [transform, mesh] =
			scene.domain()
				.view<scene::components::TransformComponent, scene::components::MeshComponent>(exclude<BoundBox>)
				.comps()
				.front();

		mesh = text::TextBuilder().face(face).text(tekst).lineWidth(box.size / transform.scale.x).build(camera);
	}

	/*if (input::Keyboard::W.down()) {
		camera.move({ 0, 1 });
	}
	if (input::Keyboard::A.down()) {
		camera.move({ -1, 0 });
	}
	if (input::Keyboard::S.down()) {
		camera.move({ 0, -1 });
	}
	if (input::Keyboard::D.down()) {
		camera.move({ 1, 0 });
	}*/

	if (input::Keyboard::F11.pressed()) {
		auto& window = *gfx::Renderer::getCurrent()->getWindow();
		window.toggleFullscreen();
	}
}
