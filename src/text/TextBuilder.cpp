#include <memory>

#include <archimedes/Logger.h>
#include <archimedes/asset/mesh/Mesh.h>
#include <archimedes/text/ConvertTo.h>
#include <archimedes/text/TextBuilder.h>
#include <unictype.h>
#include <unilbrk.h>

namespace arch::text {

TextBuilder& TextBuilder::_setText(std::u32string&& str) {
	_text = std::move(str);

	return *this;
}

TextBuilder& TextBuilder::face(const font::Face& face) {
	_face = std::addressof(face);
	if (_tabWidth == -1) {
		_tabWidth = _face->glyphData(U' ')->advance * 4;
	}

	return *this;
}

TextBuilder& TextBuilder::camera(const Camera& camera) {
	_camera = std::addressof(camera);

	return *this;
}

TextBuilder& TextBuilder::lineWidth(float em) {
	_lineWidth = em;
	return *this;
}

TextBuilder& TextBuilder::tabWidth(float spaces) {
	_tabWidth = _face->glyphData(U' ')->advance * spaces;
	return *this;
}

TextBuilder& TextBuilder::tabWidthEm(float em) {
	_tabWidth = em;
	return *this;
}

TextBuilder& TextBuilder::lineSpacing(float em) {
	_lineSpacing = em;
	return *this;
}

TextBuilder& TextBuilder::fragmentShader(std::string_view path) {
	_fragmentShaderPath = path;
	return *this;
}

TextBuilder& TextBuilder::warn(bool value) {
	_warn = value;
	return *this;
}

scene::components::MeshComponent TextBuilder::computeFor(WordsData& data) const {
	scene::components::MeshComponent mesh{};

	if (!_camera && _warn) {
		log::warn("TextBuilder: camera is not set");
		return mesh;
	}

	_layoutWordsAndBreakLines(data);

	mesh.mesh = asset::mesh::Mesh::create<gfx::VertexData>(data.vertices, data.indices);
	mesh.pipeline = gfx::Renderer::getCurrent()->getPipelineManager()->create(
		{ .vertexShaderPath = "shaders/vertex_default.glsl",
		  .fragmentShaderPath = _fragmentShaderPath,
		  .textures = { _face->atlasTexture() },
		  .buffers = { _camera->buffer() } }
	);
	return mesh;
}

scene::components::MeshComponent TextBuilder::computeFor(ecs::Domain& domain, const ecs::Entity entity) const {
	return computeFor(domain.getComponent<WordsData>(entity));
}

scene::components::MeshComponent TextBuilder::computeFor(scene::Entity entity) const {
	return computeFor(entity.getComponent<WordsData>());
}

std::tuple<scene::components::MeshComponent, WordsData> TextBuilder::build() {
	std::tuple<scene::components::MeshComponent, WordsData> result{};
	auto&& [mesh, data] = result;

	data = _computeWords();
	mesh = computeFor(data);

	return result;
}

void TextBuilder::buildTo(ecs::Domain& domain, const ecs::Entity entity) {
	auto& mesh = domain.addComponent<scene::components::MeshComponent>(entity);
	auto& words = domain.addComponent<WordsData>(entity);
	std::tie(mesh, words) = build();
}

void TextBuilder::buildTo(scene::Entity entity) {
	auto& mesh = entity.addComponent<scene::components::MeshComponent>();
	auto& words = entity.addComponent<WordsData>();
	std::tie(mesh, words) = build();
}

void TextBuilder::buildOff(ecs::Domain& domain, const ecs::Entity entity) {
	if (auto wordsOpt = domain.tryGetComponent<WordsData>(entity)) {
		domain.addComponent<scene::components::MeshComponent>(entity) = computeFor(wordsOpt);
	} else if (_warn) {
		log::warn("TextBuilder: entity {:v} does not have WordsData component", entity);
	}
}

void TextBuilder::buildOff(scene::Entity entity) {
	if (auto wordsOpt = entity.getComponentOpt<WordsData>()) {
		entity.addComponent<scene::components::MeshComponent>() = computeFor(wordsOpt);
	} else if (_warn) {
		log::warn("TextBuilder: entity {:v} does not have WordsData component", entity.handle());
	}
}

namespace {

void writeVerticesAndIndices(
	std::vector<gfx::VertexData>& vertices,
	std::vector<u32>& indices,
	const font::GlyphData& glyphData,
	const float inWordX
) {
	const float dX[] = { 0.f, -glyphData.planeBounds.width };
	const float dY[] = { 0.f, glyphData.planeBounds.height };
	const float uvX[] = { glyphData.uv.first.x, glyphData.uv.second.x };
	const float uvY[] = { glyphData.uv.first.y, glyphData.uv.second.y };

	const u32 indicesDelta = vertices.size();
	for (auto&& i : { 2u, 0u, 1u, 3u, 2u, 1u }) {
		indices.push_back(i + indicesDelta);
	}

	const auto basePos = -float3(glyphData.planeBounds.left + inWordX, glyphData.planeBounds.top, 0);

	vertices.emplace_back(float3(dX[0], dY[0], 0) + basePos, float2(uvX[0], uvY[0]));
	vertices.emplace_back(float3(dX[1], dY[0], 0) + basePos, float2(uvX[1], uvY[0]));
	vertices.emplace_back(float3(dX[0], dY[1], 0) + basePos, float2(uvX[0], uvY[1]));
	vertices.emplace_back(float3(dX[1], dY[1], 0) + basePos, float2(uvX[1], uvY[1]));
}

bool handleSpecialChar(float3& pos, float& inWordX, const std::u32string& text, const u32 i, const float tabWidth) {
	switch (text[i]) {
		case U'\t':
			pos.x += tabWidth;
			inWordX += tabWidth;
			return true;
	}
	return false;
}

} // namespace

constexpr float nan = std::numeric_limits<float>::quiet_NaN();

WordsData TextBuilder::_computeWords() const {
	WordsData result;
	auto&& [geometryData, glyphIndexes, vertices, indices] = result;

	if (_text.empty()) {
		return result;
	} else if (!_face) {
		log::error("TextBuilder: Face not set");
		return result;
	}

	const auto len = _text.length();
	vertices.reserve(4 * len);
	indices.reserve(6 * len);

	auto linebreaks = std::vector<char>(len, 0);
	u32_possible_linebreaks(_textUC(), len, "UTF-32", linebreaks.data());

	float3 pos = {};
	float graphPosX = 0;
	u32 line = 0;
	bool inWord = false;
	float inWordX = {};
	float newLineSpacing = {};

	float wordBegin = 0;
	float graphBegin = nan;

	u32 vfirst = 0;
	u32 vlast = 0;

	auto startWord = [&](u32 startIdx) {
		inWord = true;
		inWordX = 0;
		wordBegin = pos.x;
		graphPosX = pos.x;
		graphBegin = nan;
		vfirst = 0;
		vlast = 0;

		auto& newGeometryData = geometryData.emplace_back();
		newGeometryData.forcedNewLines = line;
		newGeometryData.additionalLineSpacing = newLineSpacing;

		glyphIndexes.emplace_back().first = startIdx;
	};
	auto endWord = [&](char32_t newLine, u32 endIdx) {
		auto& geometry = geometryData.back();
		if (inWord) {
			geometry.absLength = pos.x - wordBegin;
			geometry.graphLength = graphPosX - wordBegin;
			geometry.graphBegin = graphBegin;
			geometry.vfirst = vfirst;
			geometry.vlast = vlast;

			glyphIndexes.back().last = endIdx;

			inWord = false;
		}
		if (newLine) {
			if (newLine == U'\n') {
				newLineSpacing += _lineSpacing;
			}
			++line;
			pos.x = 0;
		}
	};

	startWord(0u);

	for (auto i = 0uz; i != len; ++i) {
		const auto linebreak = linebreaks[i];
		if (linebreak == UC_BREAK_MANDATORY || linebreak == UC_BREAK_CR_BEFORE_LF) {
			endWord(_text[i], i);

			if (linebreak == UC_BREAK_CR_BEFORE_LF) {
				++i;
			}
		} else {
			if (linebreak == UC_BREAK_POSSIBLE) {
				endWord(false, i);
			}
			if (!inWord) {
				startWord(i);
			}

			if (uc_is_property_default_ignorable_code_point(_text[i])) {
				continue;
			}

			const auto kerning = i == 0 ? 0.f : _face->kerning(_text[i - 1], _text[i]);
			pos.x += kerning;
			inWordX += kerning;

			if (!handleSpecialChar(pos, inWordX, _text, i, _tabWidth)) {
				auto&& glyphData = _face->glyphData(_text[i]).getOr(_face->placeholder());
				if (!glyphData.advanceOnly()) { // visible glyph
					if (inWord && std::isnan(graphBegin)) {
						graphBegin = pos.x - wordBegin;
						vfirst = vertices.size();
					}

					writeVerticesAndIndices(vertices, indices, glyphData, inWordX);

					graphPosX = pos.x + glyphData.planeBounds.right;
					vlast = vertices.size();
				}
				pos.x += glyphData.advance;
				inWordX += glyphData.advance;
			}
		}
	}

	endWord(false, len);

	return result;
}

void TextBuilder::_layoutWordsAndBreakLines(WordsData& data) const {
	if (data.geometryData.empty()) {
		return;
	} else if (_warn && std::abs(_lineWidth) < 1e-5f) {
		log::warn("TextBuilder: lineWidth ({}) is {} to 0.0", _lineWidth, _lineWidth == 0.f ? "equal" : "close");
	}

	const float lineHeight = _face->metrics().lineHeight;
	u32 addedLines = 0;
	float currX = 0;

	for (const auto&& [i, geometry] : data.geometryData | std::views::enumerate) {
		if (i != 0 && data.geometryData[i - 1].forcedNewLines != geometry.forcedNewLines) {
			currX = 0;
		}

		if (currX != 0 && currX + geometry.graphLength > _lineWidth) {
			++addedLines;
			currX = 0;
		}

		if (_warn && geometry.graphLength > _lineWidth) {
			log::warn(
				"TextBuilder: word [{}; {}) exceeded line width ({:.3f} > {:.3f})",
				data.glyphIndexes[i].first,
				data.glyphIndexes[i].last,
				geometry.graphLength,
				_lineWidth
			);
		}

		const auto begin = data.vertices.begin() + geometry.vfirst;
		const auto end = data.vertices.begin() + geometry.vlast;
		const auto deltaY = lineHeight * (float(geometry.forcedNewLines + addedLines) + geometry.additionalLineSpacing);
		for (auto& vertex : std::ranges::subrange(begin, end)) {
			vertex.position -= float3(geometry.verticesOffset, 0);
			vertex.position.x -= currX;
			vertex.position.y += deltaY;
		}
		geometry.verticesOffset = { -currX, deltaY };

		currX += geometry.absLength;
	}
}

} // namespace arch::text

