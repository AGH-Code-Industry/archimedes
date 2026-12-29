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

struct BoundBox {
	float size;
};

constexpr std::string_view fontName = "Arial";

static std::u32string currentText =
	U"Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et "
	U"dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex "
	U"ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat "
	U"nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit "
	U"anim id est laborum.";

constexpr float lineSpacing = 0.16;

void TestApp::init() {
	auto scene = createRef<Scene>();
	scene::SceneManager::get()->changeScene(scene);

	auto&& fontDB = font::FontDB::get();
	auto& face = fontDB[fontName]->regular()->assure();

	auto& renderer = *gfx::Renderer::getCurrent();
	auto& window = *renderer.getWindow();

	auto& camera = scene->domain().global<Camera>();

	float fontSize = 20.f;
	float boxSize = 300.f;
	{ // bounding box

		Color color = { 1, 0, 0, 1 };
		auto texture = renderer.getTextureManager()->createTexture2D(1, 1, &color);

		auto e = scene->newEntity();
		auto& box = e.addComponent<BoundBox>(boxSize);
		auto&& t = e.addComponent<scene::components::TransformComponent>({
			{ -window.size().x / 2, 200, 0.f },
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
			{ -window.size().x / 2, window.size().y / 2 - 100.f, 0.f },
			{ 0.f, 0.f, 0.f, 1.f },
			{ fontSize, fontSize, 0.f }
		});

		text::TextBuilder()
			.face(face)
			.text(currentText)
			.lineWidth(boxSize / fontSize)
			.camera(camera)
			.lineSpacing(lineSpacing)
			.buildTo(e);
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
	bool resizeText = false;

	if (input::Keyboard::arrowUp.down()) {
		const float mul = std::max(input::Keyboard::arrowUp.shift() * 4, 1);
		auto&& [textTransform] =
			scene.domain().view<scene::components::TransformComponent>(exclude<BoundBox>).comps().front();
		textTransform.scale.x += .25 * mul;
		textTransform.scale.y += .25 * mul;
		resizeText = true;
	}
	if (input::Keyboard::arrowDown.down()) {
		const float mul = std::max(input::Keyboard::arrowDown.shift() * 4, 1);
		auto&& [textTransform] =
			scene.domain().view<scene::components::TransformComponent>(exclude<BoundBox>).comps().front();
		textTransform.scale.x -= .25 * mul;
		textTransform.scale.y -= .25 * mul;
		resizeText = true;
	}

	if (input::Keyboard::arrowRight.down()) {
		const float mul = std::max(input::Keyboard::arrowRight.shift() * 4, 1);
		auto&& [box, t] = scene.domain().view<BoundBox, scene::components::TransformComponent>().comps().front();
		box.size += 1 * mul;
		t.scale.x = box.size * 2;
		resizeText = true;
	}
	if (input::Keyboard::arrowLeft.down()) {
		const float mul = std::max(input::Keyboard::arrowLeft.shift() * 4, 1);
		auto&& [box, t] = scene.domain().view<BoundBox, scene::components::TransformComponent>().comps().front();
		box.size -= 1 * mul;
		t.scale.x = box.size * 2;
		resizeText = true;
	}

	auto keyCodes = std::vector<int>();

	keyCodes.append_range(std::views::iota('A', 'Z' + 1));
	keyCodes.append_range(std::views::iota('0', '9' + 1));
	keyCodes.push_back(' ');

	auto textInput = [](const input::Key& key, const input::KeyState keyState = input::KeyState::down) {
		return (key.pressed() || key.repeat()) && key.has(keyState);
	};

	for (auto& keyCode : keyCodes) {
		auto& key = input::Key::get(keyCode);
		if (textInput(key)) {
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

			currentText += character;
		}
	}

	if (textInput(input::Keyboard::backspace)) {
		recomputeText = true;
		currentText.pop_back();
	}
	if (textInput(input::Keyboard::enter) || textInput(input::Keyboard::numEnter)) {
		recomputeText = true;
		if (textInput(input::Keyboard::enter, input::KeyState::shift)) {
			currentText += U'\v';
		} else {
			currentText += U'\n';
		}
	}
	if (textInput(input::Keyboard::tab)) {
		recomputeText = true;
		currentText += U'\t';
	}

	if (resizeText) {
		auto&& fontDB = font::FontDB::get();
		auto& face = fontDB[fontName]->regular()->assure();

		auto&& [box] = scene.domain().view<BoundBox>().comps().front();

		auto&& [transform, mesh, data] =
			scene.domain()
				.view<scene::components::TransformComponent, scene::components::MeshComponent, text::WordsData>()
				.comps()
				.front();

		mesh = text::TextBuilder()
				   .face(face)
				   .lineWidth(box.size / transform.scale.x)
				   .camera(camera)
				   .lineSpacing(lineSpacing)
				   .computeFor(data);
	} else if (recomputeText) {
		auto&& fontDB = font::FontDB::get();
		auto& face = fontDB[fontName]->regular()->assure();

		auto&& [box] = scene.domain().view<BoundBox>().comps().front();

		auto&& [transform, mesh, data] =
			scene.domain()
				.view<scene::components::TransformComponent, scene::components::MeshComponent, text::WordsData>()
				.comps()
				.front();

		std::tie(mesh, data) = text::TextBuilder()
								   .face(face)
								   .lineWidth(box.size / transform.scale.x)
								   .text(currentText)
								   .camera(camera)
								   .lineSpacing(lineSpacing)
								   .build();
	}

	if (input::Keyboard::F11.pressed()) {
		auto& window = *gfx::Renderer::getCurrent()->getWindow();
		window.toggleFullscreen();
	}
}
