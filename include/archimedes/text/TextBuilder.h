#pragma once

#include <any>
#include <string>
#include <vector>

#include <archimedes/Camera.h>
#include <archimedes/Font.h>
#include <archimedes/Math.h>
#include <archimedes/ecs/Domain.h>
#include <archimedes/gfx/Vertex.h>
#include <archimedes/scene/Entity.h>
#include <archimedes/scene/components/MeshComponent.h>

namespace arch::text {

/// @brief Holds geometry data of a word in em units
struct WordGeometry {
	/// @brief How many new-lines were before this word
	u32 forcedNewLines = 0;
	/// @brief Additional line spacing in em units
	float additionalLineSpacing = 0;

	/// @brief Absolute length of word
	float absLength = 0;
	/// @brief Length of word's visible part
	float graphLength = 0;
	/// @brief Position of word's first visible glyph
	float graphBegin = 0;

	/// @brief Word position relative to text origin
	float2 verticesOffset = { 0, 0 };
	/// @brief Index of word's first vertex
	u32 vfirst = 0;
	/// @brief Index past-the-last word's last vertex
	u32 vlast = 0;
};

/// @brief Holds indexes of word's glyphs in text
struct WordGlyphIndexes {
	u32 first = 0;
	u32 last = 0;
};

/// @brief Data of text divided into words
struct WordsData {
	/// @brief Words geometry data
	std::vector<WordGeometry> geometryData;
	/// @brief Words glyph indexes
	std::vector<WordGlyphIndexes> glyphIndexes;
	/// @brief Words vertices
	std::vector<gfx::VertexData> vertices;
	/// @brief Words indices
	std::vector<u32> indices;
};

/// @brief Stores
struct Text {
	std::u32string text;
};

/// @brief Helper class for creating text
/// @details Meant to be used in chains
class TextBuilder {
public:
	/// @brief Sets text
	/// @param str - text to set
	template<class C>
	TextBuilder& text(std::basic_string_view<C> str);
	/// @brief Sets text
	/// @param str - text to set
	template<class C>
	TextBuilder& text(const std::basic_string<C>& str);
	/// @brief Sets text
	/// @param str - text to set
	template<class C>
	TextBuilder& text(const C* str);

	/// @brief Sets face of text
	TextBuilder& face(const font::Face& face);

	/// @brief Sets camera to position text on
	TextBuilder& camera(const Camera& camera);

	/// @brief Sets maximum line width in em units
	/// @param em - maximum line width in em units
	TextBuilder& lineWidth(float em);

	/// @brief Sets width of a tab character
	/// @param spaces - tab width in spaces
	TextBuilder& tabWidth(float spaces = 4);
	/// @brief Sets width of a tab character
	/// @param em - tab width in em units
	TextBuilder& tabWidthEm(float em);

	/// @brief Sets additional line spacing in em units
	/// @details This spacing is applied to lines separated by '\n' character
	/// @param em - additional line spacing
	TextBuilder& lineSpacing(float em);

	/// @brief Sets path to a fragment shader
	/// @detail Specified shader needs to support MSDF atlases
	/// @param path - path to fragment shader
	TextBuilder& fragmentShader(std::string_view path = "shaders/text/fragment_atlas.glsl");

	/// @brief Whether TextBuilder should print warnings, false by default
	TextBuilder& warn(bool value);

	/// @brief Computes MeshComponent for given WordsData
	scene::components::MeshComponent computeFor(WordsData& data) const;
	/// @brief Computes MeshComponent for WordsData of given entity
	scene::components::MeshComponent computeFor(ecs::Domain& domain, const ecs::Entity entity) const;
	/// @brief Computes MeshComponent for WordsData of given entity
	scene::components::MeshComponent computeFor(scene::Entity entity) const;

	/// @brief Builds MeshComponent and WordsData of set text
	std::tuple<scene::components::MeshComponent, WordsData> build();
	/// @brief Builds MeshComponent and WordsData for given entity
	void buildTo(ecs::Domain& domain, const ecs::Entity entity);
	/// @brief Builds MeshComponent and WordsData for given entity
	void buildTo(scene::Entity entity);
	/// @brief Builds MeshComponent for given entity, based on existing WordData
	void buildOff(ecs::Domain& domain, const ecs::Entity entity);
	/// @brief Builds MeshComponent for given entity, based on existing WordData
	void buildOff(scene::Entity entity);

private:

	TextBuilder& _setText(std::u32string&& str);

	// divides text into words and computes vertices
	WordsData _computeWords() const;
	// breaks text
	void _layoutWordsAndBreakLines(WordsData& data) const;

	// returns text as unicode integers
	const uint32_t* _textUC() const { return reinterpret_cast<const uint32_t*>(_text.c_str()); }

	// returns text as unicode integers
	uint32_t* _textUC() { return reinterpret_cast<uint32_t*>(_text.data()); }

	std::u32string _text = {};
	const font::Face* _face = {};
	const Camera* _camera = {};
	std::string _fragmentShaderPath = "shaders/text/fragment_atlas.glsl";
	float _lineWidth = 0;
	float _tabWidth = -1;
	float _lineSpacing = 0;
	bool _warn = false;
};

} // namespace arch::text

#include "TextBuilder.hpp"
