#include "ppsspp_config.h"

#include "Common/Render/Text/draw_text_xbox360.h"

#if PPSSPP_PLATFORM(XBOX360)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

#include "Common/Data/Encoding/Utf8.h"
#include "Common/Data/Text/I18n.h"
#include "Common/File/VFS/VFS.h"
#include "Common/Log.h"
#include "Common/Render/Text/draw_text.h"
#include "Common/StringUtils.h"

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "ext/imgui/imstb_truetype.h"

namespace {

enum class BidiClass : u8 {
	L,
	R,
	EN,
	AN,
	WS,
	ON,
};

enum JoinType : u8 {
	JOIN_NONE = 0,
	JOIN_RIGHT = 1,
	JOIN_DUAL = 2,
};

struct ArabicForm {
	uint32_t base;
	uint16_t isolated;
	uint16_t finalForm;
	uint16_t initialForm;
	uint16_t medialForm;
	u8 join;
};

// Arabic Presentation Forms-B. DejaVu Sans carries all of these, including the
// Persian letters and the lam-alef ligatures that the UI translations use.
static const ArabicForm kArabicForms[] = {
	{0x0621, 0xFE80, 0x0000, 0x0000, 0x0000, JOIN_NONE},
	{0x0622, 0xFE81, 0xFE82, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0623, 0xFE83, 0xFE84, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0624, 0xFE85, 0xFE86, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0625, 0xFE87, 0xFE88, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C, JOIN_DUAL},
	{0x0627, 0xFE8D, 0xFE8E, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92, JOIN_DUAL},
	{0x0629, 0xFE93, 0xFE94, 0x0000, 0x0000, JOIN_RIGHT},
	{0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98, JOIN_DUAL},
	{0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C, JOIN_DUAL},
	{0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0, JOIN_DUAL},
	{0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4, JOIN_DUAL},
	{0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8, JOIN_DUAL},
	{0x062F, 0xFEA9, 0xFEAA, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0630, 0xFEAB, 0xFEAC, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0631, 0xFEAD, 0xFEAE, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0632, 0xFEAF, 0xFEB0, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4, JOIN_DUAL},
	{0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8, JOIN_DUAL},
	{0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC, JOIN_DUAL},
	{0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0, JOIN_DUAL},
	{0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4, JOIN_DUAL},
	{0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8, JOIN_DUAL},
	{0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC, JOIN_DUAL},
	{0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0, JOIN_DUAL},
	{0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4, JOIN_DUAL},
	{0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8, JOIN_DUAL},
	{0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC, JOIN_DUAL},
	{0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0, JOIN_DUAL},
	{0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4, JOIN_DUAL},
	{0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8, JOIN_DUAL},
	{0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC, JOIN_DUAL},
	{0x0648, 0xFEED, 0xFEEE, 0x0000, 0x0000, JOIN_RIGHT},
	{0x0649, 0xFEEF, 0xFEF0, 0x0000, 0x0000, JOIN_RIGHT},
	{0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4, JOIN_DUAL},
	{0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59, JOIN_DUAL},
	{0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D, JOIN_DUAL},
	{0x0698, 0xFB8A, 0xFB8B, 0x0000, 0x0000, JOIN_RIGHT},
	{0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91, JOIN_DUAL},
	{0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95, JOIN_DUAL},
	{0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF, JOIN_DUAL},
};

static const ArabicForm *FindArabicForm(uint32_t cp) {
	for (const ArabicForm &form : kArabicForms) {
		if (form.base == cp)
			return &form;
	}
	return nullptr;
}

static bool IsLamAlef(uint32_t cp) {
	return cp == 0x0622 || cp == 0x0623 || cp == 0x0625 || cp == 0x0627;
}

static uint32_t LamAlefForm(uint32_t alef, bool joinedFromRight) {
	switch (alef) {
	case 0x0622: return joinedFromRight ? 0xFEF6 : 0xFEF5;
	case 0x0623: return joinedFromRight ? 0xFEF8 : 0xFEF7;
	case 0x0625: return joinedFromRight ? 0xFEFA : 0xFEF9;
	case 0x0627: return joinedFromRight ? 0xFEFC : 0xFEFB;
	default: return 0;
	}
}

static bool IsArabicMark(uint32_t cp) {
	return (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 || (cp >= 0x06D6 && cp <= 0x06ED) || (cp >= 0x08D3 && cp <= 0x08FF);
}

static bool IsBidiControl(uint32_t cp) {
	return cp == 0x200E || cp == 0x200F || (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069);
}

static bool IsArabicDigit(uint32_t cp) {
	return (cp >= 0x0660 && cp <= 0x0669) || (cp >= 0x06F0 && cp <= 0x06F9);
}

static bool IsArabicLetter(uint32_t cp) {
	if (FindArabicForm(cp) != nullptr || cp == 0x0640)
		return true;
	if (cp >= 0x0621 && cp <= 0x064A)
		return true;
	if (cp >= 0x066E && cp <= 0x06D5)
		return !IsArabicMark(cp) && !IsArabicDigit(cp);
	return (cp >= 0xFB50 && cp <= 0xFDFF) || (cp >= 0xFE70 && cp <= 0xFEFF);
}

static bool IsHebrew(uint32_t cp) {
	return (cp >= 0x0590 && cp <= 0x05FF) || (cp >= 0xFB1D && cp <= 0xFB4F);
}

static bool IsLatin(uint32_t cp) {
	if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z'))
		return true;
	if (cp >= 0x00C0 && cp <= 0x024F)
		return cp != 0x00D7 && cp != 0x00F7;
	if (cp >= 0x0370 && cp <= 0x052F)
		return true;
	// Keep scripts that DejaVu does not have from being reversed as if they were Arabic.
	return cp >= 0x2E80;
}

static BidiClass GetBidiClass(uint32_t cp) {
	if (IsArabicDigit(cp))
		return BidiClass::AN;
	if (cp >= '0' && cp <= '9')
		return BidiClass::EN;
	if (IsArabicLetter(cp) || IsHebrew(cp))
		return BidiClass::R;
	if (IsLatin(cp))
		return BidiClass::L;
	if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r')
		return BidiClass::WS;
	return BidiClass::ON;
}

static bool IsNeutral(BidiClass cls) {
	return cls == BidiClass::WS || cls == BidiClass::ON;
}

static bool CanJoinRight(uint32_t cp) {
	if (cp == 0x0640)
		return true;
	const ArabicForm *form = FindArabicForm(cp);
	return form && form->join != JOIN_NONE;
}

static bool CanJoinLeft(uint32_t cp) {
	if (cp == 0x0640)
		return true;
	const ArabicForm *form = FindArabicForm(cp);
	return form && form->join == JOIN_DUAL;
}

static uint32_t ShapedForm(uint32_t cp, bool joinPrev, bool joinNext) {
	const ArabicForm *form = FindArabicForm(cp);
	if (!form)
		return cp;
	if (form->join == JOIN_NONE)
		return form->isolated;
	if (form->join == JOIN_RIGHT) {
		if (joinPrev && form->finalForm)
			return form->finalForm;
		return form->isolated;
	}
	if (joinPrev && joinNext && form->medialForm)
		return form->medialForm;
	if (joinNext && form->initialForm)
		return form->initialForm;
	if (joinPrev && form->finalForm)
		return form->finalForm;
	return form->isolated;
}

static int PrevJoiningIndex(const std::vector<uint32_t> &cps, int index) {
	for (int i = index - 1; i >= 0; --i) {
		uint32_t cp = cps[i];
		if (cp == 0x200C)
			return -1;
		if (cp == 0x200D || IsBidiControl(cp) || IsArabicMark(cp))
			continue;
		return i;
	}
	return -1;
}

static int NextJoiningIndex(const std::vector<uint32_t> &cps, int index) {
	for (int i = index + 1; i < (int)cps.size(); ++i) {
		uint32_t cp = cps[i];
		if (cp == 0x200C)
			return -1;
		if (cp == 0x200D || IsBidiControl(cp) || IsArabicMark(cp))
			continue;
		return i;
	}
	return -1;
}

struct Cluster {
	uint32_t cp = 0;
	uint32_t fallbackCp = 0;
	std::vector<uint32_t> marks;
};

struct ShapedLine {
	bool explicitRtl = false;
	std::vector<Cluster> clusters;
};

static ShapedLine ShapeLine(std::string_view text) {
	ShapedLine result;
	std::vector<uint32_t> cps;
	UTF8 decoder(text);
	while (!decoder.end()) {
		uint32_t cp = decoder.next();
		if (cp == 0x202B)
			result.explicitRtl = true;
		if (IsBidiControl(cp) || cp == '\r')
			continue;
		cps.push_back(cp);
	}

	auto addCluster = [&](uint32_t shaped, uint32_t original) {
		Cluster cluster;
		cluster.cp = shaped;
		cluster.fallbackCp = original;
		result.clusters.push_back(std::move(cluster));
	};

	for (int i = 0; i < (int)cps.size(); ++i) {
		uint32_t cp = cps[i];

		if (cp == 0x200C || cp == 0x200D)
			continue;

		if (cp == 0x0644) {
			int next = NextJoiningIndex(cps, i);
			if (next >= 0 && IsLamAlef(cps[next])) {
				int prev = PrevJoiningIndex(cps, i);
				bool joinedFromRight = prev >= 0 && CanJoinLeft(cps[prev]) && CanJoinRight(cp);
				uint32_t ligature = LamAlefForm(cps[next], joinedFromRight);
				Cluster cluster;
				cluster.cp = ligature;
				cluster.fallbackCp = cp;
				for (int j = i + 1; j < next; ++j) {
					if (IsArabicMark(cps[j]))
						cluster.marks.push_back(cps[j]);
				}
				result.clusters.push_back(std::move(cluster));
				i = next;
				continue;
			}
		}

		if (IsArabicMark(cp)) {
			if (!result.clusters.empty())
				result.clusters.back().marks.push_back(cp);
			continue;
		}

		if (FindArabicForm(cp) != nullptr || cp == 0x0640) {
			int prev = PrevJoiningIndex(cps, i);
			int next = NextJoiningIndex(cps, i);
			bool joinPrev = prev >= 0 && CanJoinLeft(cps[prev]) && CanJoinRight(cp);
			bool joinNext = next >= 0 && CanJoinLeft(cp) && CanJoinRight(cps[next]);
			addCluster(ShapedForm(cp, joinPrev, joinNext), cp);
		} else {
			addCluster(cp, cp);
		}
	}
	return result;
}

static bool IsDigitClass(BidiClass cls) {
	return cls == BidiClass::EN || cls == BidiClass::AN;
}

static bool IsNumericSeparator(uint32_t cp) {
	return cp == '.' || cp == '/' || cp == ':' || cp == '-' || cp == ',' || cp == '+' || cp == 0x00D7;
}

static uint32_t BracketMatch(uint32_t cp) {
	switch (cp) {
	case '(': return ')';
	case ')': return '(';
	case '[': return ']';
	case ']': return '[';
	case '{': return '}';
	case '}': return '{';
	case 0x00AB: return 0x00BB;
	case 0x00BB: return 0x00AB;
	default: return cp;
	}
}

static bool IsBracketOpen(uint32_t cp) {
	return cp == '(' || cp == '[' || cp == '{' || cp == 0x00AB;
}

static bool IsBracketClose(uint32_t cp) {
	return cp == ')' || cp == ']' || cp == '}' || cp == 0x00BB;
}

static std::vector<Cluster> ReorderBidi(const ShapedLine &line) {
	const std::vector<Cluster> &clusters = line.clusters;
	const int n = (int)clusters.size();
	if (n == 0)
		return {};

	std::vector<BidiClass> cls(n);
	for (int i = 0; i < n; ++i)
		cls[i] = GetBidiClass(clusters[i].cp);

	bool baseRtl = line.explicitRtl;
	for (int i = 0; i < n; ++i) {
		if (cls[i] == BidiClass::R) {
			baseRtl = true;
			break;
		}
		if (cls[i] == BidiClass::L) {
			baseRtl = false;
			break;
		}
	}

	// For neutral resolution, numbers behave like R (UAX #9 N1/N2).
	std::vector<int> context(n, -1);
	std::vector<int> finalOverride(n, -1);
	for (int i = 0; i < n; ++i) {
		if (cls[i] == BidiClass::R)
			context[i] = 1;
		else if (cls[i] == BidiClass::L)
			context[i] = 0;
		else if (IsDigitClass(cls[i]))
			context[i] = 1;
	}

	// A percent sign directly next to a number belongs to the number (UAX #9 W5).
	for (int i = 0; i < n; ++i) {
		if (clusters[i].cp != '%' && clusters[i].cp != 0x066A)
			continue;
		const bool adjacentDigit = (i > 0 && IsDigitClass(cls[i - 1])) || (i + 1 < n && IsDigitClass(cls[i + 1]));
		if (adjacentDigit) {
			context[i] = 1;
			finalOverride[i] = 0;
		}
	}

	// Resolve paired brackets together (a simplified UAX #9 N0), so "(PSP)" stays
	// a single left-to-right unit inside an Arabic sentence and Arabic brackets are mirrored later.
	std::vector<std::pair<int, int>> bracketPairs;
	std::vector<int> bracketStack;
	for (int i = 0; i < n; ++i) {
		uint32_t cp = clusters[i].cp;
		if (IsBracketOpen(cp)) {
			bracketStack.push_back(i);
		} else if (IsBracketClose(cp)) {
			for (int j = (int)bracketStack.size() - 1; j >= 0; --j) {
				if (BracketMatch(clusters[bracketStack[j]].cp) != cp)
					continue;
				bracketPairs.push_back({bracketStack[j], i});
				bracketStack.resize(j);
				break;
			}
		}
	}
	const int embedding = baseRtl ? 1 : 0;
	for (const auto &pair : bracketPairs) {
		int open = pair.first;
		int close = pair.second;
		bool hasR = false;
		bool hasL = false;
		for (int j = open + 1; j < close; ++j) {
			if (cls[j] == BidiClass::R || IsDigitClass(cls[j]))
				hasR = true;
			else if (cls[j] == BidiClass::L)
				hasL = true;
		}
		int dir = embedding;
		if (embedding == 1) {
			if (hasR)
				dir = 1;
			else if (hasL)
				dir = 0;
		} else {
			if (hasL)
				dir = 0;
			else if (hasR)
				dir = 1;
		}
		context[open] = dir;
		context[close] = dir;
	}

	for (int i = 0; i < n; ) {
		if (!IsNeutral(cls[i]) || context[i] != -1) {
			++i;
			continue;
		}
		int start = i;
		while (i < n && IsNeutral(cls[i]) && context[i] == -1)
			++i;
		int end = i;

		int before = -1;
		for (int j = start - 1; j >= 0; --j) {
			if (context[j] != -1) {
				before = context[j];
				break;
			}
		}
		int after = -1;
		for (int j = end; j < n; ++j) {
			if (context[j] != -1) {
				after = context[j];
				break;
			}
		}

		int resolved;
		if (before != -1 && after != -1 && before == after)
			resolved = before;
		else if (before == -1 && after != -1)
			resolved = after;
		else if (before != -1 && after == -1)
			resolved = before;
		else
			resolved = baseRtl ? 1 : 0;

		// Keep dates and fractions such as 2026/12/25 or 1/2 in reading order.
		bool numericSeparators = true;
		for (int j = start; j < end; ++j) {
			if (!IsNumericSeparator(clusters[j].cp)) {
				numericSeparators = false;
				break;
			}
		}
		if (numericSeparators) {
			const bool leftDigit = start > 0 && IsDigitClass(cls[start - 1]);
			const bool rightDigit = end < n && IsDigitClass(cls[end]);
			const bool digitAdjacent = leftDigit || rightDigit;
			const bool joinToNumber = (leftDigit && rightDigit) ||
				(digitAdjacent && (clusters[start].cp == '-' || clusters[start].cp == '.'));
			if (joinToNumber)
				resolved = 0;
		}

		for (int j = start; j < end; ++j)
			context[j] = resolved;
	}

	std::vector<bool> rtlDir(n);
	for (int i = 0; i < n; ++i) {
		if (finalOverride[i] != -1)
			rtlDir[i] = finalOverride[i] == 1;
		else if (cls[i] == BidiClass::R)
			rtlDir[i] = true;
		else if (cls[i] == BidiClass::L || IsDigitClass(cls[i]))
			rtlDir[i] = false;
		else
			rtlDir[i] = context[i] == 1;
	}

	struct Run {
		int start;
		int end;
		bool rtl;
	};
	std::vector<Run> runs;
	for (int i = 0; i < n; ) {
		int start = i;
		bool rtl = rtlDir[i];
		while (i < n && rtlDir[i] == rtl)
			++i;
		runs.push_back({start, i, rtl});
	}

	std::vector<Cluster> visual;
	visual.reserve(n);
	auto appendCluster = [&](int index, bool rtlRun) {
		Cluster cluster = clusters[index];
		if (rtlRun) {
			uint32_t mirrored = BracketMatch(cluster.cp);
			if (mirrored != cluster.cp) {
				cluster.cp = mirrored;
				cluster.fallbackCp = mirrored;
			}
		}
		visual.push_back(std::move(cluster));
	};
	auto appendRun = [&](const Run &run) {
		if (run.rtl) {
			for (int j = run.end - 1; j >= run.start; --j)
				appendCluster(j, true);
		} else {
			for (int j = run.start; j < run.end; ++j)
				appendCluster(j, false);
		}
	};
	if (baseRtl) {
		for (int i = (int)runs.size() - 1; i >= 0; --i)
			appendRun(runs[i]);
	} else {
		for (const Run &run : runs)
			appendRun(run);
	}
	return visual;
}

struct FontFace {
	std::vector<uint8_t> data;
	stbtt_fontinfo info{};
	bool valid = false;
};

struct StyleFont {
	const FontFace *face = nullptr;
	float scale = 1.0f;
	float ascent = 0.0f;
	float descent = 0.0f;
	float lineHeight = 0.0f;
};

struct LayoutCluster {
	int glyph = 0;
	float advance = 0.0f;
	std::vector<int> marks;
};

struct LineLayout {
	std::vector<LayoutCluster> clusters;
	float width = 0.0f;
	float xOffset = 0.0f;
};

class TextDrawerXbox360 final : public TextDrawer {
public:
	explicit TextDrawerXbox360(Draw::DrawContext *draw) : TextDrawer(draw) {
		LoadFace("DejaVuSans.ttf", &regular_);
		LoadFace("DejaVuSans-Bold.ttf", &bold_);
	}

	~TextDrawerXbox360() override {
		ClearCache();
		ClearFonts();
	}

	bool IsReady() const override {
		return regular_.valid;
	}

protected:
	void EnsureFont(const FontStyle &style) override {
		if (fonts_.find(style) != fonts_.end())
			return;
		const FontFace *face = (style.flags & FontStyleFlags::Bold) ? &bold_ : &regular_;
		if (!face->valid)
			face = &regular_;
		if (!face->valid)
			return;
		const float pixelHeight = std::max(1.0f, 1.25f * style.sizePts / (dpiScale_ > 0.0f ? dpiScale_ : 1.0f));
		StyleFont font;
		font.face = face;
		font.scale = stbtt_ScaleForPixelHeight(&face->info, pixelHeight);
		int ascent = 0, descent = 0, lineGap = 0;
		stbtt_GetFontVMetrics(&face->info, &ascent, &descent, &lineGap);
		font.ascent = ascent * font.scale;
		font.descent = descent * font.scale;
		font.lineHeight = ceilf(font.ascent - font.descent + lineGap * font.scale) + 4.0f;
		fonts_[style] = font;
	}

	void MeasureStringInternal(const FontStyle &style, std::string_view str, float *w, float *h) override {
		*w = 1.0f;
		*h = 1.0f;
		const StyleFont *font = FindFont(style);
		if (!font || !font->face)
			return;
		std::vector<std::string_view> lines;
		SplitString(str, '\n', lines);
		float maxWidth = 1.0f;
		for (std::string_view line : lines) {
			if (line.empty())
				line = " ";
			LineLayout layout = LayoutLine(*font, line);
			maxWidth = std::max(maxWidth, layout.width);
		}
		*w = maxWidth;
		*h = font->lineHeight * (float)std::max<size_t>(1, lines.size());
	}

	bool DrawStringBitmap(const FontStyle &style, std::vector<uint8_t> &bitmapData, TextStringEntry &entry, Draw::DataFormat texFormat, std::string_view str, int align, bool fullColor) override {
		(void)fullColor;
		if (str.empty()) {
			bitmapData.clear();
			return false;
		}
		const StyleFont *font = FindFont(style);
		if (!font || !font->face)
			return false;

		std::vector<std::string_view> lines;
		SplitString(str, '\n', lines);
		if (lines.empty())
			lines.push_back(str);

		std::vector<LineLayout> layouts;
		layouts.reserve(lines.size());
		float maxWidth = 1.0f;
		for (std::string_view line : lines) {
			if (line.empty())
				line = " ";
			layouts.push_back(LayoutLine(*font, line));
			maxWidth = std::max(maxWidth, layouts.back().width);
		}

		entry.texture = nullptr;
		entry.width = std::max(1, (int)ceilf(maxWidth));
		entry.height = std::max(1, (int)ceilf(font->lineHeight * (float)layouts.size()));
		entry.bmWidth = (entry.width + 3) & ~3;
		entry.bmHeight = entry.height;
		entry.shadowPad = 0;
		entry.lastUsedFrame = frameCount_;

		std::vector<uint8_t> alpha(entry.bmWidth * entry.bmHeight, 0);
		for (size_t i = 0; i < layouts.size(); ++i) {
			DrawLine(alpha, entry.bmWidth, entry.bmHeight, *font, layouts[i], (float)i * font->lineHeight, (float)entry.width, align);
		}
		ConvertBitmap(alpha, entry.bmWidth, entry.bmHeight, texFormat, bitmapData);
		return true;
	}

	bool SupportsColorEmoji() const override {
		return false;
	}

	void ClearFonts() override {
		fonts_.clear();
	}

private:
	bool LoadFace(const char *filename, FontFace *face) {
		if (!g_VFS.ReadFileInto(filename, &face->data) || face->data.empty()) {
			ERROR_LOG(Log::G3D, "TextDrawerXbox360: failed to read %s from VFS", filename);
			return false;
		}
		const int offset = stbtt_GetFontOffsetForIndex(face->data.data(), 0);
		if (offset < 0 || !stbtt_InitFont(&face->info, face->data.data(), offset)) {
			ERROR_LOG(Log::G3D, "TextDrawerXbox360: failed to parse %s", filename);
			face->data.clear();
			return false;
		}
		face->valid = true;
		DEBUG_LOG(Log::G3D, "TextDrawerXbox360: loaded %s (%u bytes)", filename, (unsigned)face->data.size());
		return true;
	}

	const StyleFont *FindFont(const FontStyle &style) {
		EnsureFont(style);
		auto iter = fonts_.find(style);
		return iter == fonts_.end() ? nullptr : &iter->second;
	}

	static int FindGlyph(const StyleFont &font, uint32_t cp) {
		return stbtt_FindGlyphIndex(&font.face->info, (int)cp);
	}

	LineLayout LayoutLine(const StyleFont &font, std::string_view text) const {
		LineLayout layout;
		ShapedLine shaped = ShapeLine(text);
		std::vector<Cluster> visual = ReorderBidi(shaped);
		if (visual.empty())
			return layout;

		float pen = 0.0f;
		float minX = 0.0f;
		float maxX = 0.0f;
		for (const Cluster &cluster : visual) {
			int glyph = FindGlyph(font, cluster.cp);
			if (!glyph)
				glyph = FindGlyph(font, cluster.fallbackCp);
			int advanceWidth = 0;
			stbtt_GetGlyphHMetrics(&font.face->info, glyph, &advanceWidth, nullptr);
			const float advance = advanceWidth * font.scale;
			int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
			stbtt_GetGlyphBitmapBox(&font.face->info, glyph, font.scale, font.scale, &x0, &y0, &x1, &y1);
			minX = std::min(minX, pen + (float)x0);
			maxX = std::max(maxX, pen + (float)x1);

			LayoutCluster placed;
			placed.glyph = glyph;
			placed.advance = advance;
			const float baseCenter = pen + advance * 0.5f;
			for (uint32_t markCp : cluster.marks) {
				int markGlyph = FindGlyph(font, markCp);
				if (!markGlyph)
					continue;
				int mx0 = 0, my0 = 0, mx1 = 0, my1 = 0;
				stbtt_GetGlyphBitmapBox(&font.face->info, markGlyph, font.scale, font.scale, &mx0, &my0, &mx1, &my1);
				const float markCenter = ((float)mx0 + (float)mx1) * 0.5f;
				const float markPen = baseCenter - markCenter;
				minX = std::min(minX, markPen + (float)mx0);
				maxX = std::max(maxX, markPen + (float)mx1);
				placed.marks.push_back(markGlyph);
			}
			layout.clusters.push_back(std::move(placed));
			pen += advance;
		}
		maxX = std::max(maxX, pen);
		const float left = std::min(0.0f, minX);
		const float right = std::max(0.0f, maxX);
		layout.xOffset = -left;
		layout.width = std::max(1.0f, ceilf(right - left));
		return layout;
	}

	void DrawLine(std::vector<uint8_t> &alpha, int width, int height, const StyleFont &font, const LineLayout &layout, float lineTop, float maxWidth, int align) const {
		float x = 0.0f;
		if (align & ALIGN_HCENTER)
			x = (maxWidth - layout.width) * 0.5f;
		else if (align & ALIGN_RIGHT)
			x = maxWidth - layout.width;
		x += layout.xOffset;
		const float baseline = lineTop + 2.0f + font.ascent;
		float pen = x;
		for (const LayoutCluster &cluster : layout.clusters) {
			DrawGlyph(alpha, width, height, font, cluster.glyph, pen, baseline);
			const float baseCenter = pen + cluster.advance * 0.5f;
			int above = 0;
			int below = 0;
			for (int markGlyph : cluster.marks) {
				int mx0 = 0, my0 = 0, mx1 = 0, my1 = 0;
				stbtt_GetGlyphBitmapBox(&font.face->info, markGlyph, font.scale, font.scale, &mx0, &my0, &mx1, &my1);
				const float markCenter = ((float)mx0 + (float)mx1) * 0.5f;
				const float markPen = baseCenter - markCenter;
				float yShift = 0.0f;
				if ((float)(my0 + my1) < 0.0f) {
					yShift = -(float)above * 1.5f;
					++above;
				} else {
					yShift = (float)below * 1.5f;
					++below;
				}
				DrawGlyph(alpha, width, height, font, markGlyph, markPen, baseline + yShift);
			}
			pen += cluster.advance;
		}
	}

	void DrawGlyph(std::vector<uint8_t> &alpha, int width, int height, const StyleFont &font, int glyph, float penX, float penY) const {
		int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
		stbtt_GetGlyphBitmapBox(&font.face->info, glyph, font.scale, font.scale, &x0, &y0, &x1, &y1);
		const int gw = x1 - x0;
		const int gh = y1 - y0;
		if (gw <= 0 || gh <= 0)
			return;
		std::vector<uint8_t> bitmap((size_t)gw * gh);
		stbtt_MakeGlyphBitmap(&font.face->info, bitmap.data(), gw, gh, gw, font.scale, font.scale, glyph);
		const int dstX = (int)floorf(penX + 0.5f) + x0;
		const int dstY = (int)floorf(penY + 0.5f) + y0;
		for (int y = 0; y < gh; ++y) {
			int dy = dstY + y;
			if (dy < 0 || dy >= height)
				continue;
			for (int x = 0; x < gw; ++x) {
				int dx = dstX + x;
				if (dx < 0 || dx >= width)
					continue;
				uint8_t cov = bitmap[(size_t)y * gw + x];
				uint8_t &dst = alpha[(size_t)dy * width + dx];
				if (cov > dst)
					dst = cov;
			}
		}
	}

	void ConvertBitmap(const std::vector<uint8_t> &alpha, int width, int height, Draw::DataFormat format, std::vector<uint8_t> &out) const {
		const size_t count = (size_t)width * height;
		if (format == Draw::DataFormat::R8_UNORM) {
			out = alpha;
		} else if (format == Draw::DataFormat::R8G8B8A8_UNORM || format == Draw::DataFormat::B8G8R8A8_UNORM) {
			out.resize(count * sizeof(uint32_t));
			uint32_t *dst = (uint32_t *)out.data();
			for (size_t i = 0; i < count; ++i)
				dst[i] = AlphaToPremul8888(alpha[i]);
		} else if (format == Draw::DataFormat::R4G4B4A4_UNORM_PACK16 || format == Draw::DataFormat::B4G4R4A4_UNORM_PACK16) {
			out.resize(count * sizeof(uint16_t));
			uint16_t *dst = (uint16_t *)out.data();
			for (size_t i = 0; i < count; ++i)
				dst[i] = AlphaToPremul4444(alpha[i]);
		} else {
			out = alpha;
		}
	}

	FontFace regular_;
	FontFace bold_;
	std::map<FontStyle, StyleFont> fonts_;
};

}  // namespace

TextDrawer *CreateTextDrawerXbox360(Draw::DrawContext *draw) {
	TextDrawerXbox360 *drawer = new TextDrawerXbox360(draw);
	if (!drawer->IsReady()) {
		delete drawer;
		return nullptr;
	}
	return drawer;
}

#else

TextDrawer *CreateTextDrawerXbox360(Draw::DrawContext *draw) {
	(void)draw;
	return nullptr;
}

#endif
