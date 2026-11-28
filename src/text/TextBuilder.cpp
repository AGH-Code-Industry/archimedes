#include <memory>

#include <archimedes/Logger.h>
#include <archimedes/asset/mesh/Mesh.h>
#include <archimedes/text/ConvertTo.h>
#include <archimedes/text/TextBuilder.h>
#include <unictype.h>
#include <unilbrk.h>

namespace arch::text {

TextBuilder& TextBuilder::_setText(std::u32string&& str) & {
	_text = std::move(str);

	return *this;
}

TextBuilder&& TextBuilder::_setText(std::u32string&& str) && {
	_text = std::move(str);

	return std::move(*this);
}

TextBuilder& TextBuilder::face(const font::Face& face) & {
	_face = &face;

	return *this;
}

TextBuilder&& TextBuilder::face(const font::Face& face) && {
	_face = &face;

	return std::move(*this);
}

WordVertexData TextBuilder::_processText() const {
	WordVertexData result;
	auto&& [wordData, vertices, indices, topLeft, bottomRight] = result;

	if (_text.empty()) {
		log::error("TextBuilder: Empty text");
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
	float inWordX = {};
	float graphPosX = 0;

	u32 indicesIdx = 0;
	float wordBegin = 0;
	constexpr float nan = std::numeric_limits<float>::quiet_NaN();
	float graphBegin = nan;
	u32 vfirst = 0;
	u32 vlast = 0;

	u32 line = 0;
	bool inWord = false;

	auto startWord = [&](u32 startIdx) {
		inWord = true;
		wordBegin = pos.x;
		graphPosX = pos.x;
		graphBegin = nan;
		vfirst = 0;
		vlast = 0;
		wordData.emplace_back(0.f, 0.f, 0.f, line, startIdx);
	};
	auto endWord = [&](bool newLine, u32 endIdx) {
		if (inWord) {
			auto& currentWordData = wordData.back();
			currentWordData.length = pos.x - wordBegin;
			currentWordData.graphLength = graphPosX - wordBegin;
			currentWordData.last = endIdx;
			currentWordData.graphBegin = graphBegin;
			currentWordData.vfirst = vfirst;
			currentWordData.vlast = vlast;
			inWordX = 0;

			inWord = false;
		}
		if (newLine) {
			++line;
			pos.x = 0;
			// pos.y -= _face->metrics().lineHeight; // Y is flipped
		}
	};

	startWord(0u);

	for (auto i = 0uz; i != len; ++i) {
		const auto linebreak = linebreaks[i];
		if (linebreak == UC_BREAK_MANDATORY || linebreak == UC_BREAK_CR_BEFORE_LF) {
			endWord(true, i);

			if (linebreak == UC_BREAK_CR_BEFORE_LF) {
				++i;
			}
		} else {
			auto& currentWordData = wordData.back();
			if (linebreak == UC_BREAK_POSSIBLE) {
				endWord(false, i);
			}
			if (!inWord) {
				startWord(i);
			}

			if (uc_is_property_default_ignorable_code_point(_text[i])) {
				continue;
			}

			auto kerning = i == 0 ? 0.f : _face->kerning(_text[i - 1], _text[i]);

			auto&& glyphData = _face->glyphData(_text[i]).getOr(_face->placeholder());
			pos.x += kerning;
			inWordX += kerning;

			if (!glyphData.advanceOnly()) {
				if (inWord && std::isnan(graphBegin)) {
					graphBegin = pos.x - wordBegin;
					vfirst = vertices.size();
				}

				auto basePos = -(/*pos + */ float3(glyphData.planeBounds.left + inWordX, glyphData.planeBounds.top, 0));

				float dX[] = { 0.f, -glyphData.planeBounds.width /* / _face->resolution()*/ };
				float dY[] = { 0.f, glyphData.planeBounds.height /*/ _face->resolution()*/ };
				float uvX[] = { glyphData.uv.first.x, glyphData.uv.second.x };
				float uvY[] = { glyphData.uv.first.y, glyphData.uv.second.y };

				vertices.emplace_back(float3(dX[0], dY[0], 0) + basePos, float2(uvX[0], uvY[0]));
				vertices.emplace_back(float3(dX[1], dY[0], 0) + basePos, float2(uvX[1], uvY[0]));
				vertices.emplace_back(float3(dX[0], dY[1], 0) + basePos, float2(uvX[0], uvY[1]));
				vertices.emplace_back(float3(dX[1], dY[1], 0) + basePos, float2(uvX[1], uvY[1]));

				const auto indicesDelta = 4 * indicesIdx;
				for (auto&& i : { 2u, 0u, 1u, 3u, 2u, 1u }) {
					indices.push_back(i + indicesDelta);
				}

				++indicesIdx;
				pos.x += glyphData.advance;
				inWordX += glyphData.advance;
				graphPosX = pos.x - glyphData.advance + glyphData.planeBounds.right /*/ _face->resolution()*/;
				vlast = vertices.size();
			} else {
				pos.x += glyphData.advance;
				inWordX += glyphData.advance;
			}
		}
	}

	endWord(false, len);

	return result;
}

void TextBuilder::_lineBreak(WordVertexData& data) const {
	if (true) {
		u32 lineDelta = 0;
		float currX = 0;
		const float lineHeight = _face->metrics().lineHeight;

		float lineWidthLeft = _lineWidth;
		bool ignoreNewLineIfExceeds = false;
		for (auto&& [i, word] : data.wordData | std::views::enumerate) {
			if (ignoreNewLineIfExceeds) {
				ignoreNewLineIfExceeds = false;
				if (data.wordData[i - 1].last != word.first) {
					--lineDelta;
				}
			}
			const bool exceedsLine = _lineWidth < word.graphLength;
			if (lineWidthLeft < word.graphLength && !exceedsLine) {
				currX = 0;
				if (data.wordData[i - 1].last == word.first) {
					++lineDelta;
				}
				lineWidthLeft = _lineWidth;
			} else if (exceedsLine) {
				if (_warn) {
					log::warn(
						"TextBuilder: word [{}; {}) exceeded line width ({:.3f} > {:.3f})",
						word.first,
						word.last,
						word.graphLength,
						_lineWidth
					);
				}

				currX = 0;
				if (lineWidthLeft != _lineWidth) {
					lineWidthLeft = _lineWidth;
					if (data.wordData[i - 1].last == word.first) {
						++lineDelta;
					}
				}
				ignoreNewLineIfExceeds = true;
			}
			if (i != 0 && data.wordData[i - 1].last != word.first) {
				currX = 0;
				lineWidthLeft = _lineWidth;
			}

			const auto vBegin = data.vertices.begin() + word.vfirst;
			const auto vEnd = data.vertices.begin() + word.vlast;
			auto vs = std::vector<const VertexData*>(
				std::from_range,
				std::ranges::subrange(vBegin, vEnd) | std::views::transform([](auto&& x) { return &x; })
			);
			for (auto&& v : std::ranges::subrange(vBegin, vEnd)) {
				v.position.x -= currX /*+ word.graphBegin*/;
				v.position.y += lineHeight * (lineDelta + word.line);
			}

			lineWidthLeft -= word.length;
			currX += word.length;

			// lineDelta += wordExceededLineWidth;
		}
	}
}

scene::components::MeshComponent TextBuilder::build(const Camera& camera) {
	scene::components::MeshComponent result;

	auto data = _processText();
	_lineBreak(data);

	result.mesh = asset::mesh::Mesh::create<text::VertexData>(data.vertices, data.indices);
	result.pipeline = gfx::Renderer::getCurrent()->getPipelineManager()->create(
		{ .vertexShaderPath = "shaders/vertex_default.glsl",
		  .fragmentShaderPath = "shaders/text/fragment_atlas.glsl",
		  .textures = { _face->atlasTexture() },
		  .buffers = { camera.buffer() } }
	);

	return result;
}

} // namespace arch::text

