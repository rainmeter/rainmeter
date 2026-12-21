// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/Gfx/Types.h"
#include "../Common/InputUtil.h"
#include "MeterStringBase.h"

class Pcre;

// A text meter the user can type into. Clicking it places a caret, after which the skin routes
// keyboard input here. The text is rendered verbatim so that a caret offset is also an offset into
// the text being edited, which is why none of String's formatting options exist here. StringCase is
// the exception: it converts the text itself rather than only its rendering, so offsets still line
// up and what the skin reads back through [$Input] is what is on screen. InputCase is the same
// conversion narrowed to what the user types or pastes, and to the cases that work per character.
// Password is the other exception, and keeps the offsets in the same way: it draws one mask
// character per UTF-16 unit, so the two strings stay the same length even where they differ.
class MeterTextEdit : public MeterStringBase
{
public:
	MeterTextEdit(Skin* skin, const WCHAR* name);
	virtual ~MeterTextEdit();

	MeterTextEdit(const MeterTextEdit& other) = delete;
	MeterTextEdit& operator=(MeterTextEdit other) = delete;

	virtual UINT GetTypeID() override { return TypeID<MeterTextEdit>(); }

	virtual void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	virtual bool Update() override;
	virtual bool Draw(Gfx::Canvas& canvas) override;

	// |false| when configured in a way editing cannot support: still draws, takes no input.
	bool AcceptsInput() const { return m_AcceptsInput; }
	bool AcceptsTextInput() const { return m_AcceptsInput && !m_ReadOnly; }

	using Key = InputUtil::Key;

	bool IsSubmitKey(Key key) const;

	// Runs OnSubmitAction. Nothing may be touched afterwards: the action may refresh or close the
	// skin, which destroys this meter, so the caller redraws before calling.
	void Submit();

	const UString& GetOnFocusAction() const { return m_OnFocusAction; }

	// The counterpart for moving away from the field without submitting: fills |command| with
	// OnDismissAction. Leaves it empty when the text standing in the field is what a submit
	// already sent.
	void HandleDismiss(UString& command);

	// Focus (see also Skin, which owns which meter currently holds the caret).
	bool IsFocused() const { return m_Focused; }
	void SetFocus(bool focus);

	// Lets the caret timer skip its whole-skin redraw on ticks where the phase did not flip.
	bool NeedsCaretRedraw() const
	{
		// A hidden meter draws no caret at all, so its recorded phase would never catch up.
		return !m_ReadOnly && m_Focused && !m_Hidden && IsCaretVisible() != m_CaretDrawnVisible;
	}

	// Moves the caret to the character nearest |x|,|y|. |extend| keeps the selection anchor, as a
	// shift-click or a drag does.
	bool SetCaretFromPoint(int x, int y, bool extend = false);

	bool GetInputCaretRect(Gfx::Rect& rect);
	UINT32 GetInputIndexAtPoint(const Gfx::Point& point);

	// Routed here by the skin while this meter holds the caret. Return true if the input was
	// consumed and a redraw is needed.
	bool HandleChar(WCHAR ch);
	bool HandleText(const UString& text);
	bool HandleKeyDown(Key key, bool ctrl, bool shift);

	void SetMarkedText(const UString& text, UINT32 selectedOffset);
	void ClearMarkedText();

	UString GetInputDisplayText() const;

	UINT32 GetSelectionStart() const { return std::min(m_CaretPos, m_SelectionAnchor); }
	UINT32 GetSelectionEnd() const { return std::max(m_CaretPos, m_SelectionAnchor); }

	// Selects the word (or, failing that, the run of whitespace) around the caret.
	bool SelectWordAtCaret();
	bool SelectLineAtCaret();
	void SelectAll();
	void SelectRange(int start, int length = -1);

	virtual void SetText(UStringView text) override;

	// The value of [$Input:Match|group|]. Group 0 is the whole text; a higher group is what that
	// group of the InputFilter pattern captured, so "$50" can reach an action as "50". Empty if
	// the text does not match the pattern in full, if the group did not participate in the match,
	// or if the pattern has no such group.
	UString GetInputValue(int group);

	void ScrollByLine(int lines);
	void ResetScroll();

	void Clear();
	void Reset();

protected:
	virtual bool CanWrap() const override { return m_Multiline; }
	virtual bool ShouldTrim() const override { return false; }

	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

private:
	friend class Skin;

	void FocusBang();
	void SelectBang(int index, int length);
	void SelectAllBang();
	void SetTextBang(const WCHAR* text);
	void ScrollByLineBang(int lines);
	void ClearBang();
	void ResetBang();

	// What the last edit was, so that a run of the same kind collapses into one undo step instead
	// of making the user undo a burst of typing one character at a time.
	enum class EditKind : BYTE
	{
		None,
		Typing,
		Deleting
	};

	struct EditSnapshot
	{
		// m_Text and not m_String, which under Password holds the mask rather than the text
		// ApplySnapshot() restores.
		UString text;
		UINT32 caret;
		UINT32 anchor;
		bool trailing;
	};

	void ApplyTextTransformations(UString& text) const;

	// Rebuilds the drawn string from the edited one. Identical to it, unless Password replaces it
	// with a mask - one mask character per UTF-16 unit, so that every offset into one is still an
	// offset into the other and nothing that measures or hit-tests the text has to know.
	void SyncDrawnString();

	// The caret index one step from |pos|, or |false| where there is nowhere to step. Wraps the
	// canvas, which reports clusters in the drawn string: those are the wrong thing to step by
	// while it is masked, where each unit draws as its own mask character.
	bool GetAdjacentCaretIndex(UINT32 pos, bool forward, UINT32& adjacent);

	void DrawCaret(Gfx::Canvas& canvas);
	void DrawSelection(Gfx::Canvas& canvas);
	void DrawFocusBorder(Gfx::Canvas& canvas);

	void EnsureCaretVisible();
	void ClampTextOffset();
	FLOAT GetLineHeight();

	bool ShowingPlaceholder() const { return m_PlaceholderFormat && m_String.empty(); }

	// UpdateAutoSize() against whichever of the two texts is on screen. Every path that changes the
	// text goes through this rather than the base directly, or an edit that empties the field would
	// size it to the empty string while the placeholder is what gets drawn.
	void UpdateAutoSizeForText();

	// A Gfx::TextFormat caches a single layout, so the placeholder needs its own or every frame
	// that alternates between the two would rebuild one. Allocated only while there is one.
	void UpdatePlaceholderFormat();

	// Picks the mask character: the first the font can draw itself, so that masking does not send
	// the whole line to a fallback font and move the baseline with it. Only where there is a mask
	// to draw, and only when the font changes, since nothing else can change the answer.
	void UpdatePasswordChar();

	bool HasSelection() const { return m_CaretPos != m_SelectionAnchor; }

	// Moves the caret, collapsing the selection onto it unless |extend| is set. |trailing| says
	// which text the caret belongs to where opposing directions meet: set it when the caret
	// arrived from the left of |pos| in logical order, clear it when it arrived from the right.
	void MoveCaretTo(UINT32 pos, bool extend, bool trailing);

	// Records the pattern InputFilter resolved to, discarding what was compiled from the previous
	// one. Does not compile it: CompileInputRegExp() does, once the field is focused.
	void SetInputRegExp(const UString& pattern);

	// Compiles the recorded pattern, unless it is already compiled or already known not to. Leaves
	// the field unfiltered when it does not compile, rather than refusing everything typed into it.
	void CompileInputRegExp();

	// The text the field would hold if |text| replaced the selection, with |insert| left holding
	// the part of |text| that would actually land, after InputCase and MaxLength.
	UString PreviewReplacement(const UString& text, UString& insert) const;

	// |true| when InputFilter would allow that replacement. Checked by the callers that insert,
	// before they touch the undo stack, so that a refused edit leaves no trace of itself.
	// Deletions bypass it: a filter that refused one could leave text impossible to erase.
	bool AcceptsReplacement(const UString& text) const;

	// Replaces the selection, or inserts at the caret, leaving the caret after |text|. Truncates
	// |text| to whatever MaxLength leaves room for.
	void ReplaceSelection(const UString& text);

	// |true| when MaxLength leaves no room to insert without first replacing a selection.
	bool IsFull() const;

	// Deletes the selection, or one cluster to either side of the caret when there is none.
	void DeleteSelectionOr(bool forward);

	// Deletes the selection, or from the caret to the neighbouring word boundary.
	void DeleteWord(bool forward);

	// Start of the next word (or of the word to the left), as Ctrl+Right/Ctrl+Left move.
	UINT32 FindWordBoundary(UINT32 pos, bool forward) const;

	// Clipboard. Copying alone changes nothing on screen, so only cutting reports a redraw.
	bool CopySelection(bool cut);
	bool Paste();

	// Snapshots are taken before an edit; |kind| lets consecutive edits of a kind share a step.
	void PushUndo(EditKind kind);
	void ApplySnapshot(const EditSnapshot& snapshot);
	bool Undo();
	bool Redo();
	void ClearUndoHistory();

	// Always |true| when caret blinking is turned off system-wide.
	bool IsCaretVisible() const;

	bool m_AcceptsInput;
	bool m_ReadOnly;
	bool m_Focused;
	bool m_TrackInitialText;

	// Set by a submit and cleared by the next edit, so that leaving a field whose contents have
	// already been submitted is not also treated as abandoning them.
	bool m_Submitted;

	int m_MaxLength;
	bool m_Multiline;
	bool m_SubmitOnEnter;

	bool m_Password;
	WCHAR m_PasswordChar;

	// What InputFilter resolved to, empty when there is none. Bounds what the user may enter and
	// only that, unlike MaxLength and Multiline: text that arrived through the Text option is left
	// as it was written, so a filter set after the fact does not rewrite it.
	UString m_InputRegExpPattern;
	std::unique_ptr<Pcre> m_RegExp;
	bool m_RegExpError;

	// Converts what the user contributes - typing, paste, drops - and nothing else, so text that
	// arrived through the Text option keeps the case it was written in. StringCase, held by the
	// base, converts the whole text instead, and is applied after this one. Never TEXTCASE_PROPER,
	// which only makes sense over whole words.
	TEXTCASE m_InputCase;

	bool m_CaretDrawnVisible;
	Gfx::Color m_CaretColor;
	Gfx::Color m_SelectionColor;

	// Transparent turns the focus border off, which is the default.
	Gfx::Color m_FocusBorderColor;
	FLOAT m_FocusBorderWidth;

	// Run by Enter and by !TextEdit:Submit.
	UString m_OnSubmitAction;

	// Run when the field takes the caret.
	UString m_OnFocusAction;

	// Run when the field is left without submitting: Escape, a click elsewhere, or another window
	// taking focus.
	UString m_OnDismissAction;

	// Drawn in place of the text while nothing has been typed. Never enters m_Text, so it cannot
	// reach [$Input] and the caret can never index into it.
	UString m_PlaceholderText;
	Gfx::Color m_PlaceholderColor;
	UString m_PlaceholderFontFace;
	FLOAT m_PlaceholderFontSize;
	TEXTSTYLE m_PlaceholderStyle;

	// Allocated only while m_PlaceholderText is non-empty.
	std::unique_ptr<Gfx::TextFormat> m_PlaceholderFormat;

	// Offset into m_String, and equally into m_Text: the two are the same length here, whether or
	// not Password has replaced one with a mask.
	UINT32 m_CaretPos;

	// The end the caret is moving away from. Equal to m_CaretPos when nothing is selected.
	UINT32 m_SelectionAnchor;

	// Which side of m_CaretPos to draw on. Only visible where opposing directions meet, where one
	// index has two visual positions.
	bool m_CaretTrailing;

	// Reset whenever the caret moves, so it is solid right after a click.
	ULONGLONG m_CaretBlinkStart;

	std::vector<EditSnapshot> m_UndoStack;
	std::vector<EditSnapshot> m_RedoStack;
	EditKind m_LastEditKind;

	UString m_MarkedText;
	UINT32 m_MarkedCaret = 0;

	// What UpdateAutoSizeForText() measured the last time, so it can leave the metrics alone when
	// nothing that goes into them changed. Which of the two texts it was counts as much as the
	// text itself, the placeholder being measured in its own font.
	UString m_PreviousString;
	bool m_PreviousStringIsPlaceholder;
};
