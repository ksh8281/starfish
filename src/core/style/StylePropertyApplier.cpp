/*
 * Copyright (c) 2016-present Samsung Electronics Co., Ltd
 * Copyright (C) 1999-2003 Lars Knoll (knoll@kde.org)
 *               1999 Waldo Bastian (bastian@kde.org)
 *               2001 Andreas Schlapbach (schlpbch@iam.unibe.ch)
 *               2001-2003 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2002, 2006, 2007, 2008, 2009, 2010 Apple Inc. All rights
 * reserved.
 * Copyright (C) 2008 David Smith (catfish.man@gmail.com)
 * Copyright (C) 2010 Google Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "StarfishConfig.h"
#include "core/style/Style.h"

#include "Starfish.h"
#include "core/dom/Document.h"
#include "core/dom/Element.h"
#include "core/dom/HTMLElement.h"
#include "core/dom/svg/SVGSVGElement.h"
#include "core/page/Window.h"
#include "core/page/WebView.h"
#include "core/style/CalcData.h"
#include "core/style/ComputedStyle.h"
#include "core/style/CSSCounterFunction.h"
#include "core/style/CSSGradientValue.h"
#include "core/style/CSSParser.h"
#include "core/style/CSSProperty.h"
#include "core/style/CSSStyleDeclaration.h"
#include "core/style/CSSStyleSheet.h"
#include "core/style/FilterFunctions.h"
#include "core/style/FlexBasisData.h"
#include "core/style/NamedColors.h"
#include "core/style/RectData.h"
#include "core/style/ShadowData.h"
#include "core/style/WillChangeData.h"
#include "core/style/LengthUtil.h"

namespace Starfish {

static FontWeightValue lighterWeight(FontWeightValue weight)
{
    switch (weight) {
    case FontWeightValue::OneHundredFontWeightValue:
    case FontWeightValue::TwoHundredsFontWeightValue:
    case FontWeightValue::ThreeHundredsFontWeightValue:
    case FontWeightValue::NormalFontWeightValue:
    case FontWeightValue::FiveHundredsFontWeightValue:
        return FontWeightValue::OneHundredFontWeightValue;
    case FontWeightValue::SixHundredsFontWeightValue:
    case FontWeightValue::BoldFontWeightValue:
        return FontWeightValue::NormalFontWeightValue; // 400
    case FontWeightValue::EightHundredsFontWeightValue:
    case FontWeightValue::NineHundredsFontWeightValue:
        return FontWeightValue::BoldFontWeightValue; // 700
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static FontWeightValue bolderWeight(FontWeightValue weight)
{
    switch (weight) {
    case FontWeightValue::OneHundredFontWeightValue:
    case FontWeightValue::TwoHundredsFontWeightValue:
    case FontWeightValue::ThreeHundredsFontWeightValue:
        return FontWeightValue::NormalFontWeightValue; // 400
    case FontWeightValue::NormalFontWeightValue:
    case FontWeightValue::FiveHundredsFontWeightValue:
        return FontWeightValue::BoldFontWeightValue; // 700
    case FontWeightValue::SixHundredsFontWeightValue:
    case FontWeightValue::BoldFontWeightValue:
    case FontWeightValue::EightHundredsFontWeightValue:
    case FontWeightValue::NineHundredsFontWeightValue:
        return FontWeightValue::NineHundredsFontWeightValue; // 900
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static const int strictFontSizeTable[8][8] = {
    { 9, 9, 9, 9, 11, 14, 18, 27 },    { 9, 9, 9, 10, 12, 15, 20, 30 },
    { 9, 9, 10, 11, 13, 17, 22, 33 },  { 9, 9, 10, 12, 14, 18, 24, 36 },
    { 9, 10, 12, 13, 16, 20, 26, 39 }, // fixed font default (13)
    { 9, 10, 12, 14, 17, 21, 28, 42 }, { 9, 10, 13, 15, 18, 23, 30, 45 },
    { 9, 10, 13, 16, 18, 24, 32, 48 } // proportional font default (16)
};

static const int fontSizeTableMax = 16;
static const int fontSizeTableMin = 9;

static Length parseAbsoluteFontSize(int col, float mediumSize)
{
    int row = 0;
    if (mediumSize >= fontSizeTableMin && mediumSize <= fontSizeTableMax) {
        row = mediumSize - fontSizeTableMin;
    }

    return Length(Length::Fixed, strictFontSizeTable[row][col]);
}

// Builds `calc(100% - offset)` for an offset measured from the right/bottom
// edge. Yields no value when the offset is neither a length, a percentage nor
// a calc (e.g. a still unresolved var()), so the caller keeps its default
// instead of reading the value union through the wrong member.
static Optional<Length> farSideOffsetToLength(const CSSStyleValuePair& offset)
{
    CSSStyleValuePair::ValueKind kind = offset.valueKind();
    CalcTerm* term1 = new CalcTerm();
    if (kind == CSSStyleValuePair::ValueKind::Length) {
        term1->appendValue(CalcValue(offset.cssLengthValue()));
    } else if (kind == CSSStyleValuePair::ValueKind::Percentage) {
        term1->appendValue(CalcValue(offset.percentageValue(), true));
    } else if (kind == CSSStyleValuePair::ValueKind::CalcValueKind) {
        term1->appendValue(CalcValue(offset.calcValue()));
    } else {
        return Optional<Length>();
    }
    term1->appendValue(true, CalcValue(-1.0f, false));

    CalcTerm* term2 = new CalcTerm();
    term2->appendValue(CalcValue(1.0f, true));

    CalcData* calcData = new CalcData();
    calcData->appendTerm(term1);
    calcData->appendTerm(term2);
    return Length(calcData);
}

static Optional<Length> resolvePosition(const CSSStyleValuePair& value,
                                        SideValue nearSide, SideValue farSide)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return Length(Length::Percent, 0);
    case CSSStyleValuePair::SideValueKind: {
        SideValue side = value.sideValue();
        if (side == nearSide) {
            return Length(Length::Percent, 0);
        }
        if (side == farSide) {
            return Length(Length::Percent, 1);
        }
        if (side == SideValue::CenterSideValue) {
            return Length(Length::Percent, 0.5f);
        }
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
    case CSSStyleValuePair::ValuePairKind: {
        const auto& side = value.pairValue()->first();
        const auto& offset = value.pairValue()->second();
        STARFISH_ASSERT(side.valueKind() == CSSStyleValuePair::SideValueKind);
        STARFISH_ASSERT(offset.valueKind() == CSSStyleValuePair::Length ||
                        offset.valueKind() == CSSStyleValuePair::Percentage ||
                        offset.valueKind() == CSSStyleValuePair::CalcValueKind);
        if (side.sideValue() == nearSide) {
            return LengthUtil::convertValueToLength(offset);
        }
        STARFISH_ASSERT(side.sideValue() == farSide);
        return farSideOffsetToLength(offset);
    }
    default: {
        return LengthUtil::convertValueToLength(value).valueOr(
            Length(Length::Percent, 0));
    }
    }
}

static void setLayerPosition(ComputedStyle* style,
                             const CSSStyleValuePair& value, uint32_t layer,
                             SideValue nearSide, SideValue farSide,
                             void (*setter)(ComputedStyle*, const Length&,
                                            uint32_t))
{
    if (value.valueKind() == CSSStyleValuePair::ValueListKind) {
        auto* list = value.multiValue();
        for (uint32_t i = 0; i < list->size(); ++i) {
            setLayerPosition(style, (*list)[i], i, nearSide, farSide, setter);
        }
    } else {
        auto length = resolvePosition(value, nearSide, farSide);
        if (length.hasValue()) {
            setter(style, length.getValue(), layer);
        }
    }
}

void StyleResolver::applyAllProperty(Element* element,
                                     CSSStyleValuePair::ValueKind valueKind,
                                     ResourceURL* origin, ComputedStyle*& style,
                                     ComputedStyle* parentStyle,
                                     bool isImportant)
{
    STARFISH_ASSERT(element);
    STARFISH_ASSERT(origin);
    STARFISH_ASSERT(parentStyle);
    for (size_t i = CSSStyleValuePair::KeyKind::Unknown + 1;
         i < CSSStyleValuePair::KeyKind::KeyKindSize; i++) {
        CSSStyleValuePair::KeyKind keyKind =
            static_cast<CSSStyleValuePair::KeyKind>(i);
        if (keyKind != CSSStyleValuePair::KeyKind::All &&
            keyKind != CSSStyleValuePair::KeyKind::Direction &&
            keyKind != CSSStyleValuePair::KeyKind::UnicodeBidi &&
            keyKind != CSSStyleValuePair::KeyKind::CustomProperty) {
            CSSStyleValuePair p;
            p.setKeyKind(keyKind);
            p.setValueKind(valueKind);
            p.setFlagImportant(isImportant);
            applyProperty(element, p, origin, style, parentStyle, isImportant);
        }
    }
}

static void applyTransitionProperty(ComputedStyle* style,
                                    ComputedStyle* parentStyle,
                                    const CSSStyleValuePair& item, size_t layer)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setTransitionProperty(CSSStyleValuePair::KeyKind::All, layer);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        STARFISH_ASSERT(layer == 0);
        style->setTransitionProperty(parentStyle->transitionProperty());
        break;
    case CSSStyleValuePair::CSSPropertyNameValueKind:
        style->setTransitionProperty(item.cssPropertyNameValue(), layer);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: transition with %d",
                             item.valueKind());
    }
}

static Optional<CSSTime> resolveAnimationTime(const CSSStyleValuePair& item)
{
    switch (item.valueKind()) {
    case CSSStyleValuePair::Time:
        return item.timeValue();
    case CSSStyleValuePair::CalcValueKind:
        if (item.calcValue()->calcValueType().isTime()) {
            return item.calcValue()->timeValue();
        }
        return CSSTime(0);
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return CSSTime(0);
    default:
        return Optional<CSSTime>();
    }
}

static void applyTransitionDuration(ComputedStyle* style,
                                    ComputedStyle* parentStyle,
                                    const CSSStyleValuePair& item, size_t layer)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    if (item.valueKind() == CSSStyleValuePair::Inherit) {
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        STARFISH_ASSERT(layer == 0);
        style->setTransitionDuration(parentStyle->transitionDuration());
        return;
    }
    auto time = resolveAnimationTime(item);
    if (time.hasValue()) {
        style->setTransitionDuration(time.getValue(), layer);
    } else {
        STARFISH_UNSUPPORTED("css property: transition-duration with %d",
                             item.valueKind());
    }
}

static void applyTransitionTimingFunction(ComputedStyle* style,
                                          ComputedStyle* parentStyle,
                                          const CSSStyleValuePair& item,
                                          size_t layer)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setTransitionTimingFunction(TimingFunctionEaseValue, layer);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        STARFISH_ASSERT(layer == 0);
        style->setTransitionTimingFunction(
            parentStyle->transitionTimingFunction());
        break;
    case CSSStyleValuePair::TimingFunctionValueKind:
        style->setTransitionTimingFunction(item.timingFunctionValue(), layer);
        break;
    case CSSStyleValuePair::TimingFunctionPointerKind:
        style->setTransitionTimingFunction(item.timingFunctionPointerValue(),
                                           layer);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: transition-timing-function with %d",
                             item.valueKind());
    }
}

static void applyTransitionDelay(ComputedStyle* style,
                                 ComputedStyle* parentStyle,
                                 const CSSStyleValuePair& item, size_t layer)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    if (item.valueKind() == CSSStyleValuePair::Inherit) {
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        STARFISH_ASSERT(layer == 0);
        style->setTransitionDelay(parentStyle->transitionDelay());
        return;
    }
    auto time = resolveAnimationTime(item);
    if (time.hasValue()) {
        style->setTransitionDelay(time.getValue(), layer);
    } else {
        STARFISH_UNSUPPORTED("css property: transition-delay with %d",
                             item.valueKind());
    }
}

static void applyAnimationName(ComputedStyle* style, ComputedStyle* parentStyle,
                               const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationName(String::fromUTF8("none"), index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationName(parentStyle->animationName(), index);
        break;
    case CSSStyleValuePair::StringValueKind:
        style->setAnimationName(item.stringValue(), index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-name with %d",
                             item.valueKind());
    }
}

static void applyAnimationDuration(ComputedStyle* style,
                                   ComputedStyle* parentStyle,
                                   const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    if (item.valueKind() == CSSStyleValuePair::Inherit) {
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationDuration(parentStyle->animationDuration(), index);
        return;
    }
    auto time = resolveAnimationTime(item);
    if (time.hasValue()) {
        style->setAnimationDuration(time.getValue(), index);
    } else {
        STARFISH_UNSUPPORTED("css property: animation-duration with %d",
                             item.valueKind());
    }
}

static void applyAnimationDelay(ComputedStyle* style,
                                ComputedStyle* parentStyle,
                                const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    if (item.valueKind() == CSSStyleValuePair::Inherit) {
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationDelay(parentStyle->animationDelay(), index);
        return;
    }
    auto time = resolveAnimationTime(item);
    if (time.hasValue()) {
        style->setAnimationDelay(time.getValue(), index);
    } else {
        STARFISH_UNSUPPORTED("css property: animation-delay with %d",
                             item.valueKind());
    }
}

static void applyAnimationTimingFunction(ComputedStyle* style,
                                         ComputedStyle* parentStyle,
                                         const CSSStyleValuePair& item,
                                         size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationTimingFunction(TimingFunctionEaseValue, index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationTimingFunction(
            parentStyle->animationTimingFunction(), index);
        break;
    case CSSStyleValuePair::TimingFunctionValueKind:
        style->setAnimationTimingFunction(item.timingFunctionValue(), index);
        break;
    case CSSStyleValuePair::TimingFunctionPointerKind:
        style->setAnimationTimingFunction(item.timingFunctionPointerValue(),
                                          index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-timing-function with %d",
                             item.valueKind());
    }
}

static void applyAnimationIterationCount(ComputedStyle* style,
                                         ComputedStyle* parentStyle,
                                         const CSSStyleValuePair& item,
                                         size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationIterationCount(1.0, index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationIterationCount(
            parentStyle->animationIterationCount(), index);
        break;
    case CSSStyleValuePair::Number:
        style->setAnimationIterationCount(item.numberValue(), index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-iteration-count with %d",
                             item.valueKind());
    }
}

static void applyAnimationDirection(ComputedStyle* style,
                                    ComputedStyle* parentStyle,
                                    const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationDirection(AnimationDirectionValue::Normal, index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationDirection(parentStyle->animationDirect(), index);
        break;
    case CSSStyleValuePair::AnimationDirectionValueKind:
        style->setAnimationDirection(item.animationDirectionValue(), index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-direction with %d",
                             item.valueKind());
    }
}

static void applyAnimationPlayState(ComputedStyle* style,
                                    ComputedStyle* parentStyle,
                                    const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationPlayState(AnimationPlayStateValue::Running, index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationPlayState(parentStyle->animationPlayState(), index);
        break;
    case CSSStyleValuePair::AnimationPlayStateValueKind:
        style->setAnimationPlayState(item.animationPlayStateValue(), index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-play-state with %d",
                             item.valueKind());
    }
}

static void applyAnimationFillMode(ComputedStyle* style,
                                   ComputedStyle* parentStyle,
                                   const CSSStyleValuePair& item, size_t index)
{
    STARFISH_ASSERT(style != nullptr);
    STARFISH_ASSERT(parentStyle != nullptr);

    switch (item.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        style->setAnimationFillMode(AnimationFillModeValue::None, index);
        break;
    case CSSStyleValuePair::Inherit:
        parentStyle->markSomeNonInheritMemberExplicitlyInherited(
            item.keyKind());
        style->setAnimationFillMode(parentStyle->animationFillMode(), index);
        break;
    case CSSStyleValuePair::AnimationFillModeValueKind:
        style->setAnimationFillMode(item.animationFillModeValue(), index);
        break;
    default:
        STARFISH_UNSUPPORTED("css property: animation-fill-mode with %d",
                             item.valueKind());
    }
}

static void setLayerRepeats(ComputedStyle* style,
                            const CSSStyleValuePair& value,
                            void (ComputedStyle::*setter)(RepeatStyleValue,
                                                          uint32_t))
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        (style->*setter)(RepeatRepeatValue, 0);
        break;
    case CSSStyleValuePair::RepeatStyleValueKind:
        (style->*setter)(value.repeatStyleValue(), 0);
        break;
    default: {
        STARFISH_ASSERT(value.valueKind() == CSSStyleValuePair::ValueListKind);
        auto* list = value.multiValue();
        for (uint32_t i = 0; i < list->size(); ++i) {
            const auto& item = (*list)[i];
            if (item.valueKind() == CSSStyleValuePair::Initial) {
                (style->*setter)(RepeatRepeatValue, i);
            } else if (item.valueKind() ==
                       CSSStyleValuePair::RepeatStyleValueKind) {
                (style->*setter)(item.repeatStyleValue(), i);
            }
        }
        break;
    }
    }
}

static NEVER_INLINE void applyLayers(
    ComputedStyle* style, ComputedStyle* parentStyle,
    const CSSStyleValuePair& value,
    void (*applyLayer)(ComputedStyle*, ComputedStyle*, const CSSStyleValuePair&,
                       size_t))
{
    if (value.valueKind() != CSSStyleValuePair::ValueListKind) {
        applyLayer(style, parentStyle, value, 0);
        return;
    }
    auto* list = value.multiValue();
    for (size_t i = 0; i < list->size(); ++i) {
        applyLayer(style, parentStyle, (*list)[i], i);
    }
}

void StyleResolver::apply(Element* element,
                          const GCAtomicVector<CSSStyleValuePair>& cssValues,
                          ResourceURL* origin, ComputedStyle* style,
                          ComputedStyle* parentStyle, bool isImportant)
{
    STARFISH_ASSERT(element);
    STARFISH_ASSERT(origin);
    STARFISH_ASSERT(style);
    STARFISH_ASSERT(parentStyle);

    for (const auto& cssValue : cssValues) {
        if (isImportant != cssValue.flagImportant()) {
            continue;
        }

        if (cssValue.valueKind() ==
            CSSStyleValuePair::ValueKind::VarFunctionValueKind) {
            CSSStyleDeclaration* resolvedDeclaration =
                resolveVarValue(element, cssValue, cssValue.keyKind(),
                                cssValue.flagImportant());
            for (const auto& resolvedCssValues :
                 resolvedDeclaration->cssValues()) {
                applyProperty(element, resolvedCssValues, origin, style,
                              parentStyle, isImportant);
            }
        } else {
            applyProperty(element, cssValue, origin, style, parentStyle,
                          isImportant);
        }
    }
}

static Length resolveLengthOrAuto(const CSSStyleValuePair& value)
{
    return LengthUtil::convertValueToLength(value).valueOr(Length());
}

static NEVER_INLINE Length
resolveSVGGeometryLength(const CSSStyleValuePair& value)
{
    if (value.valueKind() == CSSStyleValuePair::Initial ||
        value.valueKind() == CSSStyleValuePair::Unset) {
        return Length(Length::Fixed, 0);
    }
    return resolveLengthOrAuto(value);
}

static NEVER_INLINE Length resolveBoxSpacing(const CSSStyleValuePair& value)
{
    return LengthUtil::convertValueToLength(value).valueOr(
        Length(Length::Fixed, 0));
}

enum class BorderSide {
    Top,
    Right,
    Bottom,
    Left,
    BlockStart,
    BlockEnd,
    InlineStart,
    InlineEnd
};

static BorderValue inheritedBorder(ComputedStyle* parent,
                                   const CSSStyleValuePair& value,
                                   BorderSide side)
{
    parent->markSomeNonInheritMemberExplicitlyInherited(value.keyKind());
    switch (side) {
    case BorderSide::BlockStart:
        return parent->borderBlockStart().borderValue();
    case BorderSide::BlockEnd:
        return parent->borderBlockEnd().borderValue();
    case BorderSide::InlineStart:
        return parent->borderInlineStart().borderValue();
    case BorderSide::InlineEnd:
        return parent->borderInlineEnd().borderValue();
    default:
        break;
    }

    auto border = parent->nullableBorder();
    if (!border) {
        BorderValue initial;
        initial.setWidth(Length(Length::Fixed, 0));
        return initial;
    }
    switch (side) {
    case BorderSide::Top:
        return border->top();
    case BorderSide::Right:
        return border->right();
    case BorderSide::Bottom:
        return border->bottom();
    case BorderSide::Left:
        return border->left();
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static BorderStyleValue resolveBorderStyle(const CSSStyleValuePair& value,
                                           ComputedStyle* parent,
                                           BorderSide side)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
        return inheritedBorder(parent, value, side).style();
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return BorderStyleValue::NoneBorderStyleValue;
    case CSSStyleValuePair::BorderStyleValueKind:
        return value.borderStyleValue();
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static Optional<Length> resolveLineWidth(const CSSStyleValuePair& value,
                                         int initial)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return Length(Length::Fixed, initial);
    case CSSStyleValuePair::Length:
        return value.lengthValue();
    case CSSStyleValuePair::BorderWidthValueKind:
        switch (value.borderWidthValue()) {
        case BorderWidthValue::ThinBorderWidthValue:
            return Length(Length::Fixed, 1);
        case BorderWidthValue::MediumBorderWidthValue:
            return Length(Length::Fixed, 3);
        case BorderWidthValue::ThickBorderWidthValue:
            return Length(Length::Fixed, 5);
        }
        return {};
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static Optional<Length> resolveBorderWidth(const CSSStyleValuePair& value,
                                           ComputedStyle* parent,
                                           BorderSide side)
{
    if (value.valueKind() == CSSStyleValuePair::Inherit) {
        // The existing block-end width inherits the parent's block-start width.
        const auto inheritedSide =
            side == BorderSide::BlockEnd ? BorderSide::BlockStart : side;
        return inheritedBorder(parent, value, inheritedSide).width();
    }
    return resolveLineWidth(value, 3);
}

static Optional<Unit::Color> resolveBorderColor(const CSSStyleValuePair& value,
                                                ComputedStyle* parent,
                                                BorderSide side)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
        return inheritedBorder(parent, value, side).color();
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return {};
    case CSSStyleValuePair::ColorValueKind:
        return value.colorValue();
    default:
        STARFISH_ASSERT(value.valueKind() ==
                        CSSStyleValuePair::NamedColorValueKind);
        if (value.namedColorValue() == NamedColor::currentColor) {
            return {};
        }
        return NamedColor::namedColorToColor(value.namedColorValue());
    }
}

static LengthSize resolveCornerRadius(const CSSStyleValuePair& value,
                                      ComputedStyle* parent,
                                      Length BorderRadiusData::*horizontal,
                                      Length BorderRadiusData::*vertical)
{
    const Length zero(Length::Fixed, 0);
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
        return LengthSize(zero, zero);
    case CSSStyleValuePair::Inherit: {
        parent->markSomeNonInheritMemberExplicitlyInherited(value.keyKind());
        auto radius = parent->borderRadius();
        return LengthSize(radius.*horizontal, radius.*vertical);
    }
    case CSSStyleValuePair::ValueListKind: {
        auto& values = *value.multiValue();
        STARFISH_ASSERT(values.size() == 1 || values.size() == 2);
        LengthSize result(zero, zero);
        const auto& first = values[0];
        if (first.valueKind() == CSSStyleValuePair::Inherit) {
            auto radius = parent->borderRadius();
            result = LengthSize(radius.*horizontal, radius.*vertical);
        } else if (first.valueKind() != CSSStyleValuePair::Initial) {
            const auto length = first.toLengthValue();
            result = LengthSize(length, length);
        }
        if (values.size() == 2) {
            const auto& second = values[1];
            if (second.valueKind() == CSSStyleValuePair::Inherit) {
                result.m_height = parent->borderRadius().*vertical;
            } else if (second.valueKind() == CSSStyleValuePair::Initial) {
                result.m_height = zero;
            } else {
                result.m_height = second.toLengthValue();
            }
        }
        return result;
    }
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static BorderImageLength resolveBorderImageLength(
    const CSSStyleValuePair& value, CSSStyleValuePair::KeyKind property)
{
    if (value.valueKind() == CSSStyleValuePair::Number) {
        return BorderImageLength(value.numberValue());
    }
    if (property == CSSStyleValuePair::BorderImageOutset) {
        return BorderImageLength(value.toLengthValue());
    }
    auto length = LengthUtil::convertValueToLength(value);
    if (length.hasValue()) {
        return BorderImageLength(length.getValue());
    }
    return BorderImageLength();
}

static BorderImageLengthBox resolveBorderImageBox(
    const ValueList& values, size_t count, CSSStyleValuePair::KeyKind property)
{
    auto top = resolveBorderImageLength(values[0], property);
    auto right =
        count > 1 ? resolveBorderImageLength(values[1], property) : top;
    auto bottom =
        count > 2 ? resolveBorderImageLength(values[2], property) : top;
    auto left =
        count > 3 ? resolveBorderImageLength(values[3], property) : right;
    return BorderImageLengthBox(left, right, top, bottom);
}

static StylePaintData* resolveSVGPaint(Element* element,
                                       const CSSStyleValuePair& value)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
        return new StylePaintData();
    case CSSStyleValuePair::None:
        return new StylePaintData(Unit::Color(0, 0, 0, 0));
    case CSSStyleValuePair::ColorValueKind:
        return new StylePaintData(value.colorValue());
    case CSSStyleValuePair::NamedColorValueKind:
        if (value.namedColorValue() == NamedColor::currentColor) {
            return new StylePaintData(NamedColor::currentColor);
        }
        return new StylePaintData(
            NamedColor::namedColorToColor(value.namedColorValue()));
    case CSSStyleValuePair::UrlValueKind: {
        auto* url = value.urlStringValue();
        if (url->startsWith("#")) {
            auto fragment = AtomicString::createAtomicString(
                element->starfish(), url->substring(1, url->length() - 1));
            return new StylePaintData(url, fragment);
        }
        return new StylePaintData(url, nullptr);
    }
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static void appendShadows(ComputedStyle* style, const CSSStyleValuePair& value)
{
    STARFISH_ASSERT(value.valueKind() == CSSStyleValuePair::ValueListKind);
    const auto& shadows = *value.multiValue();
    for (size_t i = 0; i < shadows.size(); ++i) {
        STARFISH_ASSERT(shadows[i].valueKind() ==
                        CSSStyleValuePair::ValueListKind);
        const auto& parts = *shadows[i].multiValue();
        ShadowData shadow;
        for (size_t j = 0; j < parts.size(); ++j) {
            const auto& part = parts[j];
            switch (part.valueKind()) {
            case CSSStyleValuePair::ValueListKind:
                shadow.setLengths(part.multiValue());
                break;
            case CSSStyleValuePair::NamedColorValueKind:
                shadow.setColor(
                    NamedColor::namedColorToColor(part.namedColorValue()));
                break;
            case CSSStyleValuePair::ColorValueKind:
                shadow.setColor(part.colorValue());
                break;
            case CSSStyleValuePair::KeywordValueKind:
                shadow.setInset();
                break;
            default:
                STARFISH_ASSERT_NOT_REACHED();
            }
        }
        if (value.keyKind() == CSSStyleValuePair::TextShadow) {
            style->addTextShadow(shadow);
        } else {
            style->addBoxShadow(shadow);
        }
    }
}

static void inheritBackgroundLayers(ComputedStyle* style, ComputedStyle* parent,
                                    CSSStyleValuePair::KeyKind key)
{
    parent->markSomeNonInheritMemberExplicitlyInherited(key);
    Optional<StyleBackgroundData*> layers = parent->background();
    if (!layers) {
        return;
    }
    const uint32_t count = layers->sizeOfLayers();
    for (uint32_t i = 0; i < count; ++i) {
        switch (key) {
        case CSSStyleValuePair::BackgroundImage:
            style->setBackgroundImage(layers->image(i), i);
            break;
        case CSSStyleValuePair::BackgroundPositionX:
            style->setBackgroundPositionX(layers->positionX(i), i);
            break;
        case CSSStyleValuePair::BackgroundPositionY:
            style->setBackgroundPositionY(layers->positionY(i), i);
            break;
        case CSSStyleValuePair::BackgroundRepeatX:
            style->setBackgroundRepeatX(layers->repeatX(i), i);
            break;
        case CSSStyleValuePair::BackgroundRepeatY:
            style->setBackgroundRepeatY(layers->repeatY(i), i);
            break;
        case CSSStyleValuePair::BackgroundAttachment:
            style->setBackgroundAttachment(layers->attachment(i), i);
            break;
        case CSSStyleValuePair::BackgroundClip:
            style->setBackgroundClip(layers->clip(i), i);
            break;
        case CSSStyleValuePair::BackgroundOrigin:
            style->setBackgroundOrigin(layers->origin(i), i);
            break;
        case CSSStyleValuePair::BackgroundSize:
            if (layers->sizeIsLength(i)) {
                style->setBackgroundSize(layers->sizeLengthValue(i), i);
            } else {
                style->setBackgroundSize(layers->sizeTypeValue(i), i);
            }
            break;
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
    }
}

static void inheritMaskLayers(ComputedStyle* style, ComputedStyle* parent,
                              CSSStyleValuePair::KeyKind key)
{
    parent->markSomeNonInheritMemberExplicitlyInherited(key);
    Optional<PositionedMaskData*> layers = parent->mask();
    if (!layers) {
        return;
    }
    const uint32_t count = layers->sizeOfLayers();
    for (uint32_t i = 0; i < count; ++i) {
        switch (key) {
        case CSSStyleValuePair::MaskPositionX:
            style->setMaskPositionX(layers->positionX(i), i);
            break;
        case CSSStyleValuePair::MaskPositionY:
            style->setMaskPositionY(layers->positionY(i), i);
            break;
        case CSSStyleValuePair::MaskRepeatX:
            style->setMaskRepeatX(layers->repeatX(i), i);
            break;
        case CSSStyleValuePair::MaskRepeatY:
            style->setMaskRepeatY(layers->repeatY(i), i);
            break;
        case CSSStyleValuePair::MaskSize:
            if (layers->maskSizeIsLength(i)) {
                style->setMaskSize(layers->maskSizeLengthValue(i), i);
            } else {
                style->setMaskSize(layers->maskSizeTypeValue(i), i);
            }
            break;
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
    }
}

static void applyLayerSizes(ComputedStyle* style, ComputedStyle* parent,
                            const CSSStyleValuePair& value)
{
    const bool background =
        value.keyKind() == CSSStyleValuePair::BackgroundSize;
    if (background) {
        style->resetBackgroundSizes();
    } else {
        style->resetMaskSizes();
    }
    if (value.valueKind() == CSSStyleValuePair::Inherit) {
        if (background) {
            inheritBackgroundLayers(style, parent, value.keyKind());
        } else {
            inheritMaskLayers(style, parent, value.keyKind());
        }
        return;
    }

    auto setLengthSize = [style, background](const LengthSize& size,
                                             uint32_t layer) {
        if (background) {
            style->setBackgroundSize(size, layer);
        } else {
            style->setMaskSize(size, layer);
        }
    };
    if (value.valueKind() == CSSStyleValuePair::Initial ||
        value.valueKind() == CSSStyleValuePair::Unset) {
        setLengthSize(LengthSize(), 0);
        return;
    }
    STARFISH_RELEASE_ASSERT(value.valueKind() ==
                            CSSStyleValuePair::ValueListKind);
    const auto& layers = *value.multiValue();
    for (uint32_t i = 0; i < layers.size(); ++i) {
        const auto& layer = layers[i];
        switch (layer.valueKind()) {
        case CSSStyleValuePair::BackgroundSizeValueKind:
            if (background) {
                style->setBackgroundSize(layer.backgroundSizeValue(), i);
            } else {
                style->setMaskSize(layer.backgroundSizeValue(), i);
            }
            break;
        case CSSStyleValuePair::Initial:
        case CSSStyleValuePair::Auto:
            setLengthSize(LengthSize(), i);
            break;
        case CSSStyleValuePair::ValueListKind:
            setLengthSize(
                LengthUtil::backgroundSizeToLengthSize(layer).getValue(), i);
            break;
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
    }
}

static Optional<ImageValue*> resolveLayerImage(const CSSStyleValuePair& value,
                                               ResourceURL* origin)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::UrlValueKind:
        return new ImageValue(value.urlValue(origin));
    case CSSStyleValuePair::GradientValueKind:
        return new ImageValue(value.gradientValue()->convertToGradientData());
    default:
        return {};
    }
}

static Length resolveInset(const CSSStyleValuePair& value)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
    case CSSStyleValuePair::Auto:
        return Length();
    case CSSStyleValuePair::Length:
    case CSSStyleValuePair::Percentage:
    case CSSStyleValuePair::CalcValueKind:
        return resolveLengthOrAuto(value);
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static Optional<Length> resolveBoxSize(const CSSStyleValuePair& value,
                                       ComputedStyle* parent)
{
    auto key = value.keyKind();
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
        parent->markSomeNonInheritMemberExplicitlyInherited(key);
        switch (key) {
        case CSSStyleValuePair::Width:
            return parent->width();
        case CSSStyleValuePair::MinWidth:
            return parent->minWidth();
        case CSSStyleValuePair::MaxWidth:
            return parent->maxWidth();
        case CSSStyleValuePair::Height:
            return parent->height();
        case CSSStyleValuePair::MinHeight:
            return parent->minHeight();
        case CSSStyleValuePair::MaxHeight:
            return parent->maxHeight();
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
    case CSSStyleValuePair::WidthHeightKeywordValueKind:
        if (key == CSSStyleValuePair::MinHeight) {
            return Length();
        }
        if (key == CSSStyleValuePair::MaxWidth) {
            STARFISH_UNIMPLEMENTED("MinWidth: css keyword value kind.");
            return {};
        }
        if (key != CSSStyleValuePair::Width &&
            key != CSSStyleValuePair::MinWidth) {
            STARFISH_UNIMPLEMENTED();
            return {};
        }
        switch (value.widthHeightKeywordValue()) {
        case WidthHeightKeywordValue::MinContentValue:
            return Length(Length::MinContent);
        case WidthHeightKeywordValue::MaxContentValue:
            return Length(Length::MaxContent);
        case WidthHeightKeywordValue::FitContentValue:
            return Length(Length::FitContent);
        default:
            return {};
        }
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::Unset:
    case CSSStyleValuePair::None:
        return Length();
    default:
        return resolveLengthOrAuto(value);
    }
}

static void applyBoxSize(ComputedStyle* style, ComputedStyle* parent,
                         const CSSStyleValuePair& value)
{
    auto length = resolveBoxSize(value, parent);
    if (!length.hasValue()) {
        return;
    }
    switch (value.keyKind()) {
    case CSSStyleValuePair::Width:
        style->setWidth(length.getValue());
        break;
    case CSSStyleValuePair::MinWidth:
        style->setMinWidth(length.getValue());
        break;
    case CSSStyleValuePair::MaxWidth:
        style->setMaxWidth(length.getValue());
        break;
    case CSSStyleValuePair::Height:
        style->setHeight(length.getValue());
        break;
    case CSSStyleValuePair::MinHeight:
        style->setMinHeight(length.getValue());
        break;
    case CSSStyleValuePair::MaxHeight:
        style->setMaxHeight(length.getValue());
        break;
    default:
        STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
    }
}

static Optional<Length> resolveTextSpacing(const CSSStyleValuePair& value,
                                           ComputedStyle* parent)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
    case CSSStyleValuePair::Unset:
        // Both letter-spacing and word-spacing currently inherit word spacing.
        return parent->wordSpacing();
    case CSSStyleValuePair::Normal:
    case CSSStyleValuePair::Initial:
        return Length(Length::Fixed, 0);
    case CSSStyleValuePair::Length:
    case CSSStyleValuePair::CalcValueKind:
        return resolveBoxSpacing(value);
    default:
        return {};
    }
}

static Optional<Length> resolveGap(const CSSStyleValuePair& value,
                                   ComputedStyle* parent)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
        return value.keyKind() == CSSStyleValuePair::RowGap
                   ? parent->rowGap()
                   : parent->columnGap();
    case CSSStyleValuePair::Normal:
    case CSSStyleValuePair::Initial:
        return Length(Length::Fixed, 0);
    case CSSStyleValuePair::Length:
    case CSSStyleValuePair::Percentage:
    case CSSStyleValuePair::CalcValueKind:
        return resolveBoxSpacing(value);
    default:
        return {};
    }
}

static LengthSize resolveBorderSpacing(const CSSStyleValuePair& value,
                                       ComputedStyle* parent)
{
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
    case CSSStyleValuePair::Unset:
        return LengthSize(parent->horizontalBorderSpacing(),
                          parent->verticalBorderSpacing());
    case CSSStyleValuePair::Initial:
        return LengthSize(Length(Length::Fixed, 0), Length(Length::Fixed, 0));
    case CSSStyleValuePair::Length:
    case CSSStyleValuePair::CalcValueKind: {
        const auto length = resolveBoxSpacing(value);
        return LengthSize(length, length);
    }
    default: {
        STARFISH_ASSERT(value.valueKind() == CSSStyleValuePair::ValueListKind);
        const auto& list = *value.multiValue();
        return LengthSize(resolveBoxSpacing(list[0]),
                          resolveBoxSpacing(list[1]));
    }
    }
}

static void applyCounterList(ComputedStyle* style, ComputedStyle* parent,
                             const CSSStyleValuePair& value)
{
    const bool reset = value.keyKind() == CSSStyleValuePair::CounterReset;
    Optional<CounterBaseList*> inherited;
    switch (value.valueKind()) {
    case CSSStyleValuePair::Inherit:
        parent->markSomeNonInheritMemberExplicitlyInherited(value.keyKind());
        FALLTHROUGH;
    case CSSStyleValuePair::Unset:
        inherited = reset ? parent->counterReset() : parent->counterIncrement();
        break;
    case CSSStyleValuePair::Initial:
    case CSSStyleValuePair::None:
        break;
    default: {
        const auto& list = *value.multiValue();
        STARFISH_ASSERT(list.size() % 2 == 0);
        for (size_t i = 0; i < list.size(); i += 2) {
            const auto& id = list[i].atomicStringValue();
            int32_t amount = list[i + 1].int32Value();
            if (reset) {
                style->setCounterResetItem(id, amount);
            } else {
                style->setCounterIncrementItem(id, amount);
            }
        }
        return;
    }
    }
    if (reset) {
        style->setCounterReset(inherited.valueOrNull());
    } else {
        style->setCounterIncrement(inherited.valueOrNull());
    }
}

static bool isInitialOrUnset(CSSStyleValuePair::ValueKind kind)
{
    return kind == CSSStyleValuePair::Initial ||
           kind == CSSStyleValuePair::Unset;
}

static bool isInheritOrUnset(CSSStyleValuePair::ValueKind kind)
{
    return kind == CSSStyleValuePair::Inherit ||
           kind == CSSStyleValuePair::Unset;
}

void StyleResolver::applyProperty(Element* element,
                                  const CSSStyleValuePair& newCssValue,
                                  ResourceURL* origin, ComputedStyle* style,
                                  ComputedStyle* parentStyle, bool isImportant)
{
    STARFISH_ASSERT(element);
    STARFISH_ASSERT(origin);
    STARFISH_ASSERT(style);
    STARFISH_ASSERT(parentStyle);

    const auto key = newCssValue.keyKind();
    const auto kind = newCssValue.valueKind();
    auto markIfInherited = [&] {
        if (kind == CSSStyleValuePair::Inherit) {
            parentStyle->markSomeNonInheritMemberExplicitlyInherited(key);
        }
    };

    switch (key) {
    case CSSStyleValuePair::KeyKind::Display:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_display = parentStyle->m_display;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_display = DisplayValue::InlineDisplayValue;
        } else {
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::DisplayValueKind ==
                            kind);
            style->m_display = newCssValue.displayValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::Position:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_position = parentStyle->m_position;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_position = PositionValue::StaticPositionValue;
        } else {
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::PositionValueKind ==
                            kind);
            style->m_position = newCssValue.positionValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::All:
        if ((kind == CSSStyleValuePair::ValueKind::Inherit) ||
            isInitialOrUnset(kind)) {
            markIfInherited();

            applyAllProperty(element, kind, origin, style, parentStyle,
                             isImportant);
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::Float:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_float = parentStyle->m_float;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_float = FloatValue::NoneFloatValue;
        } else {
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::FloatValueKind ==
                            kind);
            style->m_float = newCssValue.floatValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::Clear:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_clear = parentStyle->m_clear;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_clear = ClearValue::NoneClearValue;
        } else {
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::ClearValueKind ==
                            kind);
            style->m_clear = newCssValue.clearValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::Width:
    case CSSStyleValuePair::KeyKind::MinWidth:
    case CSSStyleValuePair::KeyKind::MaxWidth:
    case CSSStyleValuePair::KeyKind::Height:
    case CSSStyleValuePair::KeyKind::MinHeight:
    case CSSStyleValuePair::KeyKind::MaxHeight:
        applyBoxSize(style, parentStyle, newCssValue);
        break;
    case CSSStyleValuePair::KeyKind::Color:
        style->m_gotInheritedColor = false;
        if (isInheritOrUnset(kind)) {
            style->setColor(parentStyle->m_inheritedStyles.m_color);
            style->m_gotInheritedColor = true;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setColor(Unit::Color(0, 0, 0, 255));
        } else if (kind == CSSStyleValuePair::ValueKind::ColorValueKind) {
            style->setColor(newCssValue.colorValue());
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::NamedColorValueKind);
            if (newCssValue.namedColorValue() ==
                NamedColor::NamedColorValue::currentColor) {
                style->m_inheritedStyles.m_color =
                    parentStyle->m_inheritedStyles.m_color;
            } else {
                style->setColor(NamedColor::namedColorToColor(
                    newCssValue.namedColorValue()));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::FontSize:
        if (isInheritOrUnset(kind)) {
            style->setFontSize(parentStyle->fontSize());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setFontSize(
                parseAbsoluteFontSize(3, this->m_mediumFontSize));
        } else if (kind == CSSStyleValuePair::ValueKind::FontSizeValueKind) {
            auto size = newCssValue.fontSizeValue();
            if (size <= FontSizeValue::XXLargeFontSizeValue) {
                style->setFontSize(parseAbsoluteFontSize(
                    size - FontSizeValue::XXSmallFontSizeValue,
                    m_mediumFontSize));
            } else if (newCssValue.fontSizeValue() ==
                       FontSizeValue::XXXLargeFontSizeValue) {
                style->setFontSize(Length(
                    Length::Fixed,
                    parseAbsoluteFontSize(6, this->m_mediumFontSize).fixed() *
                        1.5f));
            } else if (newCssValue.fontSizeValue() ==
                       FontSizeValue::LargerFontSizeValue) {
                style->setFontSize(parentStyle->fontSize() * 1.2f);
            } else if (newCssValue.fontSizeValue() ==
                       FontSizeValue::SmallerFontSizeValue) {
                style->setFontSize(parentStyle->fontSize() / 1.2f);
            }
        } else {
            Optional<Length> length =
                LengthUtil::convertValueToLength(kind, newCssValue.value());
            if (length.hasValue()) {
                Length l = length.getValue();
                if (l.isViewportPercent()) {
                    style->m_seenViewPortUnitInStyle = true;
                }
                style->setFontSize(l);
            } else {
                style->setFontSize(
                    parseAbsoluteFontSize(3, this->m_mediumFontSize));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::FontStyle:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_fontStyle =
                parentStyle->m_inheritedStyles.m_fontStyle;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_fontStyle =
                FontStyleValue::NormalFontStyleValue;
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::FontStyleValueKind);
            style->m_inheritedStyles.m_fontStyle = newCssValue.fontStyleValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::FontFamily:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_fontFamilyDatas =
                parentStyle->m_inheritedStyles.m_fontFamilyDatas;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_fontFamilyDatas =
                element->document()->webView()->initialFontFamilyDatas();
        } else if (kind == CSSStyleValuePair::ValueKind::KeywordValueKind) {
            FontFamilyData* data =
                (FontFamilyData*)GC_MALLOC_ATOMIC(sizeof(FontFamilyData) * 2);
            data[0].m_length = 1;
            data[1].m_familyName = AtomicString::createAtomicString(
                element->starfish(), newCssValue.keywordValue());
            style->m_inheritedStyles.m_fontFamilyDatas = data;
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ValueListKind);
            ValueList* val = newCssValue.multiValue();
            FontFamilyData* data = (FontFamilyData*)GC_MALLOC_ATOMIC(
                sizeof(FontFamilyData) * (val->size() + 1));
            data[0].m_length = val->size();
            for (size_t i = 0; i < val->size(); i++) {
                data[i + 1].m_familyName = AtomicString::createAtomicString(
                    element->starfish(), val->at(i).keywordValue());
            }
            style->m_inheritedStyles.m_fontFamilyDatas = data;
        }
        break;
    case CSSStyleValuePair::KeyKind::FontKerning:
        if (isInheritOrUnset(kind)) {
            style->setFontKerning(parentStyle->fontKerning());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setFontKerning(FontKerningValue::FontKerningAutoValue);
        } else if (kind == CSSStyleValuePair::ValueKind::FontKerningValueKind) {
            if (newCssValue.fontKerningValue() ==
                FontKerningValue::FontKerningAutoValue) {
                style->setFontKerning(FontKerningValue::FontKerningAutoValue);
            } else if (newCssValue.fontKerningValue() ==
                       FontKerningValue::FontKerningNormalValue) {
                style->setFontKerning(FontKerningValue::FontKerningNormalValue);
            } else {
                style->setFontKerning(FontKerningValue::FontKerningNoneValue);
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FontWeight:
        // <normal> | bold | bolder | lighter | 100 | 200 | 300 | 400 | 500
        // | 600 | 700 | 800 | 900 | inherit // initial -> normal
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_fontWeight =
                parentStyle->m_inheritedStyles.m_fontWeight;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_fontWeight =
                FontWeightValue::NormalFontWeightValue;
        } else if (kind == CSSStyleValuePair::ValueKind::FontWeightValueKind) {
            if (newCssValue.fontWeightValue() ==
                FontWeightValue::FourHundredsFontWeightValue) {
                style->m_inheritedStyles.m_fontWeight =
                    FontWeightValue::NormalFontWeightValue;
            } else if (newCssValue.fontWeightValue() ==
                       FontWeightValue::SevenHundredsFontWeightValue) {
                style->m_inheritedStyles.m_fontWeight =
                    FontWeightValue::BoldFontWeightValue;
            } else if (newCssValue.fontWeightValue() ==
                       FontWeightValue::BolderFontWeightValue) {
                style->m_inheritedStyles.m_fontWeight =
                    bolderWeight(parentStyle->m_inheritedStyles.m_fontWeight);
            } else if (newCssValue.fontWeightValue() ==
                       FontWeightValue::LighterFontWeightValue) {
                style->m_inheritedStyles.m_fontWeight =
                    lighterWeight(parentStyle->m_inheritedStyles.m_fontWeight);
            } else {
                style->m_inheritedStyles.m_fontWeight =
                    newCssValue.fontWeightValue();
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::WordWrap:
    case CSSStyleValuePair::KeyKind::OverflowWrap:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_wordWrap =
                parentStyle->m_inheritedStyles.m_wordWrap;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_wordWrap =
                WordWrapValue::NormalWordWrapValue;
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::WordWrapValueKind);
            style->m_inheritedStyles.m_wordWrap = newCssValue.wordWrapValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::VerticalAlign:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setVerticalAlign(parentStyle->verticalAlign());
            markIfInherited();
            if (style->isNumericVerticalAlign())
                style->setVerticalAlignLength(
                    parentStyle->verticalAlignLength());
        } else if (isInitialOrUnset(kind)) {
            style->setVerticalAlign(VerticalAlignValue::BaselineVAlignValue);
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::VerticalAlignValueKind) {
            STARFISH_ASSERT(newCssValue.verticalAlignValue() !=
                            VerticalAlignValue::NumericVAlignValue);
            style->setVerticalAlign(newCssValue.verticalAlignValue());
        } else {
            Optional<Length> length =
                LengthUtil::convertValueToLength(kind, newCssValue.value());
            if (length.hasValue()) {
                style->setVerticalAlignLength(length.getValue());
            } else {
                style->setVerticalAlign(
                    VerticalAlignValue::BaselineVAlignValue);
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::ImageRendering:
        if (isInheritOrUnset(kind)) {
            style->setImageRendering(parentStyle->imageRendering());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setImageRendering(
                ImageRenderingValue::ImageRenderingAutoValue);
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::ImageRenderingValueKind) {
            if (newCssValue.imageRenderingValue() ==
                ImageRenderingValue::ImageRenderingAutoValue) {
                style->setImageRendering(
                    ImageRenderingValue::ImageRenderingAutoValue);
            } else if (newCssValue.imageRenderingValue() ==
                       ImageRenderingValue::ImageRenderingCrispEdgesValue) {
                style->setImageRendering(
                    ImageRenderingValue::ImageRenderingCrispEdgesValue);
            } else {
                style->setImageRendering(
                    ImageRenderingValue::ImageRenderingPixelatedValue);
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::TableLayout:
        // auto | fixed | initial | inherit
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            style->m_tableLayout = parentStyle->m_tableLayout;
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setTableLayout(TableLayoutValue::AutoTableLayoutValue);
            break;
        default:
            STARFISH_ASSERT(
                CSSStyleValuePair::ValueKind::TableLayoutValueKind == kind);
            style->setTableLayout(newCssValue.tableLayoutValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextAlign:
        if (isInheritOrUnset(kind)) {
            style->setTextAlign(parentStyle->textAlign());
            if ((kind == CSSStyleValuePair::ValueKind::Unset)) {
                style->setIsSpecifiedTextAlign(false);
            } else {
                style->setIsSpecifiedTextAlign(
                    parentStyle->isSpecifiedTextAlign());
            }
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setTextAlign(TextAlignValue::StartTextAlignValue);
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::TextAlignValueKind);
            style->setTextAlign(newCssValue.textAlignValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextIndent:
        // length | percentage | inherit
        if (isInheritOrUnset(kind)) {
            style->setTextIndent(parentStyle->textIndent());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setTextIndent(Length(Length::Fixed, 0));
        } else {
            Optional<Length> len =
                LengthUtil::convertValueToLength(kind, newCssValue.value());
            if (len.hasValue()) {
                style->setTextIndent(len.getValue());
            } else {
                style->setTextIndent(Length(Length::Fixed, 0));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::TextOverflow:
        if ((kind == CSSStyleValuePair::ValueKind::Inherit)) {
            style->setTextOverflow(parentStyle->textOverflow());
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->setTextOverflow(TextOverflowData());
        } else {
            style->setTextOverflow(newCssValue.textOverflowValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextDecorationLine:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setTextDecorationLine(parentStyle->textDecorationLine());
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            CSSStyleValuePair p;
            p.setValueKind(CSSStyleValuePair::TextDecorationLineValueKind);
            p.setValue(NoneTextDecorationLineValue);
            style->ensureTextDecorationLine()->push_back(p);
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ValueListKind);
            style->setTextDecorationLine(newCssValue.multiValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextDecorationColor:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            style->setTextDecorationColor(parentStyle->textDecorationColor());
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setTextDecorationColor(Unit::Color(0, 0, 0, 255));
            break;
        case CSSStyleValuePair::ValueKind::ColorValueKind:
            style->setTextDecorationColor(newCssValue.colorValue());
            break;
        default:
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::NamedColorValueKind);
            if (newCssValue.namedColorValue() ==
                NamedColor::NamedColorValue::currentColor) {
                style->setTextDecorationColor(
                    parentStyle->textDecorationColor());
            } else {
                style->setTextDecorationColor(NamedColor::namedColorToColor(
                    newCssValue.namedColorValue()));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::TextDecorationStyle:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            style->setTextDecorationStyle(parentStyle->textDecorationStyle());
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setTextDecorationStyle(
                TextDecorationStyleValue::SolidTextDecorationStyleValue);
            break;
        default:
            STARFISH_ASSERT(
                kind ==
                CSSStyleValuePair::ValueKind::TextDecorationStyleValueKind);
            style->setTextDecorationStyle(
                newCssValue.textDecorationStyleValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextUnderlinePosition:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setTextUnderlinePosition(
                parentStyle->textUnderlinePosition());
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->setTextUnderlinePosition(
                TextUnderlinePositionValue::AutoTextUnderlinePositionValue);
            break;
        default:
            STARFISH_ASSERT(
                kind ==
                CSSStyleValuePair::ValueKind::TextUnderlinePositionValueKind);
            style->setTextUnderlinePosition(
                newCssValue.textUnderlinePositionValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::Resize:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            style->setResize(parentStyle->resize());
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setResize(ResizeValue::NoneResizeValue);
            break;
        default:
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ResizeValueKind);
            style->setResize(newCssValue.resizeValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TextShadow: {
        if (isInheritOrUnset(kind)) {
            if (parentStyle->textShadow()) {
                style->setTextShadow(*parentStyle->textShadow());
            } else {
                style->setTextShadow(ShadowDataList());
            }
        } else if ((kind == CSSStyleValuePair::ValueKind::Initial) ||
                   (kind == CSSStyleValuePair::ValueKind::None)) {
            style->setTextShadow(ShadowDataList());
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ValueListKind);
            style->setTextShadow(ShadowDataList());
            appendShadows(style, newCssValue);
        }
    } break;
    case CSSStyleValuePair::KeyKind::BoxShadow: {
        if (isInitialOrUnset(kind)) {
            style->setBoxShadow(ShadowDataList());
            markIfInherited();
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            if (parentStyle->boxShadow()) {
                style->setBoxShadow(*parentStyle->boxShadow());
            } else {
                style->setBoxShadow(ShadowDataList());
            }
        } else if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            style->setBoxShadow(ShadowDataList());
            appendShadows(style, newCssValue);
        } else {
            style->setBoxShadow(ShadowDataList());
        }
    } break;
    case CSSStyleValuePair::KeyKind::PointerEvents:
        if (isInheritOrUnset(kind)) {
            style->setPointerEvents(parentStyle->pointerEvents());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setPointerEvents(PointerEventsAutoValue);
        } else {
            style->setPointerEvents(newCssValue.pointerEventsValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::Cursor:
        if (isInheritOrUnset(kind)) {
            style->setCursor(parentStyle->cursor());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setCursor(CursorAutoValue);
        } else {
            style->setCursor(newCssValue.cursorValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::MixBlendMode:
        if (isInheritOrUnset(kind)) {
            style->setMixBlendMode(parentStyle->mixBlendMode());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setMixBlendMode(BlendMode::Normal);
        } else {
            style->setMixBlendMode(newCssValue.blendModeValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::Direction:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_direction =
                parentStyle->m_inheritedStyles.m_direction;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_direction =
                DirectionValue::LtrDirectionValue;
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::DirectionValueKind);
            style->m_inheritedStyles.m_direction = newCssValue.directionValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::WhiteSpace:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_whiteSpace =
                parentStyle->m_inheritedStyles.m_whiteSpace;
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_whiteSpace =
                WhiteSpaceValue::NormalWhiteSpaceValue;
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::WhiteSpaceValueKind);
            style->m_inheritedStyles.m_whiteSpace =
                newCssValue.whiteSpaceValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::WordSpacing: {
        auto length = resolveTextSpacing(newCssValue, parentStyle);
        if (length.hasValue()) {
            style->setWordSpacing(length.getValue());
        }
        break;
    }
    case CSSStyleValuePair::KeyKind::LetterSpacing: {
        auto length = resolveTextSpacing(newCssValue, parentStyle);
        if (length.hasValue()) {
            style->setLetterSpacing(length.getValue());
        }
        break;
    }
    case CSSStyleValuePair::KeyKind::RowGap: {
        auto length = resolveGap(newCssValue, parentStyle);
        if (length.hasValue()) {
            style->setRowGap(length.getValue());
        }
        break;
    }
    case CSSStyleValuePair::KeyKind::ColumnGap: {
        auto length = resolveGap(newCssValue, parentStyle);
        if (length.hasValue()) {
            style->setColumnGap(length.getValue());
        }
        break;
    }
    case CSSStyleValuePair::KeyKind::BackgroundColor:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setBackgroundColor(parentStyle->backgroundColor());
        } else if (isInitialOrUnset(kind)) {
            style->setBackgroundColor(Unit::Color(0, 0, 0, 0));
        } else if (kind == CSSStyleValuePair::ValueKind::ColorValueKind) {
            style->setBackgroundColor(newCssValue.colorValue());
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::NamedColorValueKind);
            if (newCssValue.namedColorValue() ==
                NamedColor::NamedColorValue::currentColor) {
                // currentColor : represents the calculated value of the
                // element's color property
                // --> change to valid value when arrangeStyleValues()
                style->setBackgroundColorToCurrentColor();
            } else {
                style->setBackgroundColor(NamedColor::namedColorToColor(
                    newCssValue.namedColorValue()));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundImage:
        style->resetBackgroundImages();
        // NOTE Do nothing for Initial, Unset, None
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritBackgroundLayers(style, parentStyle, key);
        } else if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                auto image = resolveLayerImage(item, origin);
                if (image) {
                    style->setBackgroundImage(image.value(), i);
                } else {
                    STARFISH_RELEASE_ASSERT(
                        item.valueKind() == CSSStyleValuePair::Initial ||
                        item.valueKind() == CSSStyleValuePair::None);
                }
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundPositionX:
        style->resetBackgroundPositionXs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritBackgroundLayers(style, parentStyle, key);
        } else {
            setLayerPosition(
                style, newCssValue, 0, SideValue::LeftSideValue,
                SideValue::RightSideValue,
                [](ComputedStyle* style, const Length& length, uint32_t layer) {
                    style->setBackgroundPositionX(length, layer);
                });
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundPositionY:
        style->resetBackgroundPositionYs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritBackgroundLayers(style, parentStyle, key);
        } else {
            setLayerPosition(
                style, newCssValue, 0, SideValue::TopSideValue,
                SideValue::BottomSideValue,
                [](ComputedStyle* style, const Length& length, uint32_t layer) {
                    style->setBackgroundPositionY(length, layer);
                });
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundSize:
    case CSSStyleValuePair::KeyKind::MaskSize:
        applyLayerSizes(style, parentStyle, newCssValue);
        break;
    case CSSStyleValuePair::KeyKind::BackgroundRepeatX:
        style->resetBackgroundRepeatXs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritBackgroundLayers(style, parentStyle, key);
        } else {
            setLayerRepeats(style, newCssValue,
                            &ComputedStyle::setBackgroundRepeatX);
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundRepeatY:
        style->resetBackgroundRepeatYs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritBackgroundLayers(style, parentStyle, key);
        } else {
            setLayerRepeats(style, newCssValue,
                            &ComputedStyle::setBackgroundRepeatY);
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundAttachment:
        style->resetBackgroundAttachments();
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setBackgroundAttachment(
                BackgroundAttachmentValue::ScrollBackgroundAttachmentValue, 0);
            break;
        case CSSStyleValuePair::ValueKind::Inherit: {
            inheritBackgroundLayers(style, parentStyle, key);
        } break;
        case CSSStyleValuePair::ValueKind::ValueListKind: {
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() == CSSStyleValuePair::ValueKind::Initial) {
                    style->setBackgroundAttachment(
                        BackgroundAttachmentValue::
                            ScrollBackgroundAttachmentValue,
                        i);
                } else {
                    STARFISH_ASSERT(item.valueKind() ==
                                    CSSStyleValuePair::ValueKind::
                                        BackgroundAttachmentValueKind);
                    style->setBackgroundAttachment(
                        item.backgroundAttachmentValue(), i);
                }
            }
            break;
        }
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundClip:
        style->resetBackgroundClips();
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setBackgroundClip(BoxValue::BorderBoxBoxValue, 0);
            break;
        case CSSStyleValuePair::ValueKind::Inherit: {
            inheritBackgroundLayers(style, parentStyle, key);
        } break;
        case CSSStyleValuePair::ValueKind::ValueListKind: {
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() == CSSStyleValuePair::ValueKind::Initial) {
                    style->setBackgroundClip(BoxValue::BorderBoxBoxValue, i);
                } else {
                    STARFISH_ASSERT(item.valueKind() ==
                                    CSSStyleValuePair::ValueKind::BoxValueKind);
                    style->setBackgroundClip(item.boxValue(), i);
                }
            }
            break;
        }
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::BackgroundOrigin:
        style->resetBackgroundOrigins();
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setBackgroundOrigin(BoxValue::PaddingBoxBoxValue, 0);
            break;
        case CSSStyleValuePair::ValueKind::Inherit: {
            inheritBackgroundLayers(style, parentStyle, key);
        } break;
        case CSSStyleValuePair::ValueKind::ValueListKind: {
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() == CSSStyleValuePair::ValueKind::Initial) {
                    style->setBackgroundOrigin(BoxValue::PaddingBoxBoxValue, i);
                } else {
                    STARFISH_ASSERT(item.valueKind() ==
                                    CSSStyleValuePair::ValueKind::BoxValueKind);
                    style->setBackgroundOrigin(item.boxValue(), i);
                }
            }
            break;
        }
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskImage:
        // NOTE Do nothing for Initial, Unset, None, Inherit
        style->resetMaskImage();
        if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                auto image = resolveLayerImage(item, origin);
                if (image) {
                    style->setMaskImage(image.value(), i);
                } else {
                    STARFISH_UNSUPPORTED("css property: mask-image with %d",
                                         item.valueKind());
                }
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskPositionX:
        style->resetMaskPositionXs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritMaskLayers(style, parentStyle, key);
        } else {
            setLayerPosition(
                style, newCssValue, 0, SideValue::LeftSideValue,
                SideValue::RightSideValue,
                [](ComputedStyle* style, const Length& length, uint32_t layer) {
                    style->setMaskPositionX(length, layer);
                });
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskPositionY:
        style->resetMaskPositionYs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritMaskLayers(style, parentStyle, key);
        } else {
            setLayerPosition(
                style, newCssValue, 0, SideValue::TopSideValue,
                SideValue::BottomSideValue,
                [](ComputedStyle* style, const Length& length, uint32_t layer) {
                    style->setMaskPositionY(length, layer);
                });
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskRepeatX:
        style->resetMaskRepeatXs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritMaskLayers(style, parentStyle, key);
        } else {
            setLayerRepeats(style, newCssValue, &ComputedStyle::setMaskRepeatX);
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskRepeatY:
        style->resetMaskRepeatYs();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            inheritMaskLayers(style, parentStyle, key);
        } else {
            setLayerRepeats(style, newCssValue, &ComputedStyle::setMaskRepeatY);
        }
        break;
    case CSSStyleValuePair::KeyKind::MaskType:
        style->resetMaskTypes();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setMaskType(parentStyle->maskType());
        } else if (isInitialOrUnset(kind)) {
            style->setMaskType(MaskTypeValue::LuminanceMaskTypeValue);
        } else {
            style->setMaskType(newCssValue.maskTypeValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeOpacity:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeOpacity(parentStyle->strokeOpacity());
        } else if (isInitialOrUnset(kind)) {
            style->setStrokeOpacity(1);
        } else {
            float beforeClip = newCssValue.numberValue();
            style->setStrokeOpacity(
                beforeClip < 0 ? 0 : (beforeClip > 1.0 ? 1.0 : beforeClip));
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeLineCap:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeLineCap(parentStyle->strokeLineCap());
        } else if (isInitialOrUnset(kind)) {
            style->setStrokeLineCap(StrokeLineCap::Butt);
        } else {
            style->setStrokeLineCap(newCssValue.strokeLineCap());
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeLineJoin:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeLineJoin(parentStyle->strokeLineJoin());
        } else if (isInitialOrUnset(kind)) {
            style->setStrokeLineJoin(StrokeLineJoin::Miter);
        } else {
            style->setStrokeLineJoin(newCssValue.strokeLineJoin());
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeMiterLimit:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeMiterLimit(parentStyle->strokeMiterLimit());
        } else if (isInitialOrUnset(kind)) {
            style->setStrokeMiterLimit(4);
        } else {
            style->setStrokeMiterLimit(newCssValue.numberValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeDasharray:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeDashArray(parentStyle->strokeDasharray());
        } else if (isInitialOrUnset(kind)) {
        } else {
            ValueList* list = newCssValue.multiValue();
            GCAtomicVector<double> array;
            for (unsigned int i = 0; i < list->size(); i++) {
                if ((*list)[i].valueKind() == CSSStyleValuePair::Number) {
                    array.push_back((*list)[i].numberValue());
                }
            }
            style->setStrokeDashArray(array);
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeDashoffset:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setStrokeDashoffset(parentStyle->strokeDashoffset());
        } else if (isInitialOrUnset(kind)) {
            style->setStrokeDashoffset(0);
        } else {
            style->setStrokeDashoffset(newCssValue.numberValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::TransitionProperty:
        style->resetTransitionProperties();
        applyLayers(style, parentStyle, newCssValue, applyTransitionProperty);
        break;
    case CSSStyleValuePair::KeyKind::TransitionDuration:
        style->resetTransitionDurations();
        applyLayers(style, parentStyle, newCssValue, applyTransitionDuration);
        break;
    case CSSStyleValuePair::KeyKind::TransitionTimingFunction:
        style->resetTransitionTimingFunctions();
        applyLayers(style, parentStyle, newCssValue,
                    applyTransitionTimingFunction);
        break;
    case CSSStyleValuePair::KeyKind::TransitionDelay:
        style->resetTransitionDelays();
        applyLayers(style, parentStyle, newCssValue, applyTransitionDelay);
        break;
    case CSSStyleValuePair::KeyKind::AnimationName:
        style->resetAnimationNames();
        applyLayers(style, parentStyle, newCssValue, applyAnimationName);
        break;
    case CSSStyleValuePair::KeyKind::AnimationDuration:
        style->resetAnimationDurations();
        applyLayers(style, parentStyle, newCssValue, applyAnimationDuration);
        break;
    case CSSStyleValuePair::KeyKind::AnimationTimingFunction:
        style->resetAnimationTimingFunctions();
        applyLayers(style, parentStyle, newCssValue,
                    applyAnimationTimingFunction);
        break;
    case CSSStyleValuePair::KeyKind::AnimationDelay:
        style->resetAnimationDelays();
        applyLayers(style, parentStyle, newCssValue, applyAnimationDelay);
        break;
    case CSSStyleValuePair::KeyKind::AnimationIterationCount:
        style->resetAnimationIterationCount();
        applyLayers(style, parentStyle, newCssValue,
                    applyAnimationIterationCount);
        break;
    case CSSStyleValuePair::KeyKind::AnimationDirection:
        style->resetAnimationDirection();
        applyLayers(style, parentStyle, newCssValue, applyAnimationDirection);
        break;
    case CSSStyleValuePair::KeyKind::AnimationPlayState:
        style->resetAnimationPlayState();
        applyLayers(style, parentStyle, newCssValue, applyAnimationPlayState);
        break;
    case CSSStyleValuePair::KeyKind::AnimationFillMode:
        style->resetAnimationFillMode();
        applyLayers(style, parentStyle, newCssValue, applyAnimationFillMode);
        break;
    case CSSStyleValuePair::KeyKind::BorderImageSlice:
        if (isInitialOrUnset(kind)) {
            style->setBorderImageSlices(
                BorderImageLengthBox(Length(Length::Percent, 1.0)));
            style->setBorderImageSliceFill(false);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setBorderImageSlices(parentStyle->border().image().slices());
            style->setBorderImageSliceFill(
                parentStyle->border().image().sliceFill());
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ValueListKind);
            ValueList* values = newCssValue.multiValue();
            unsigned int size = values->size();
            if ((*values)[size - 1].valueKind() ==
                CSSStyleValuePair::ValueKind::KeywordValueKind) {
                style->setBorderImageSliceFill(true);
                size--;
            }

            style->setBorderImageSlices(
                resolveBorderImageBox(*values, size, key));
        }
        break;
    case CSSStyleValuePair::KeyKind::BorderImageSource:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            BorderData pBorder = parentStyle->border();
            style->setBorderImageSource(pBorder.image().url());
        } else if (isInitialOrUnset(kind)) {
            style->setBorderImageSource(String::emptyString);
        } else if (kind == CSSStyleValuePair::ValueKind::None) {
            style->setBorderImageSource(String::emptyString);
        } else if (kind == CSSStyleValuePair::ValueKind::GradientValueKind) {
            style->setBorderImageSource(newCssValue.gradientValue());
        } else {
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::UrlValueKind == kind);
            style->setBorderImageSource(newCssValue.urlValue(origin));
        }
        break;
    case CSSStyleValuePair::KeyKind::BorderImageRepeat:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            BorderImageData borderImage = parentStyle->border().image();
            style->setBorderImageRepeatX(borderImage.repeatX());
            style->setBorderImageRepeatY(borderImage.repeatY());
        } else if (isInitialOrUnset(kind)) {
            style->setBorderImageRepeatX(BorderImageRepeatValue::StretchValue);
            style->setBorderImageRepeatY(BorderImageRepeatValue::StretchValue);
        } else if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            if (list->size() == 1) {
                style->setBorderImageRepeatX(
                    (*list)[0].borderImageRepeatValue());
                style->setBorderImageRepeatY(
                    (*list)[0].borderImageRepeatValue());
            } else if (list->size() == 2) {
                style->setBorderImageRepeatX(
                    (*list)[0].borderImageRepeatValue());
                style->setBorderImageRepeatY(
                    (*list)[1].borderImageRepeatValue());
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::BorderImageOutset:
    case CSSStyleValuePair::KeyKind::BorderImageWidth: {
        const bool outset = key == CSSStyleValuePair::BorderImageOutset;
        BorderImageLengthBox box;
        if (kind == CSSStyleValuePair::Inherit) {
            parentStyle->markSomeNonInheritMemberExplicitlyInherited(key);
            auto border = parentStyle->border();
            box = outset ? border.image().outsets() : border.image().widths();
        } else if (isInitialOrUnset(kind)) {
            box = outset ? BorderImageLengthBox(Length(Length::Fixed, 0))
                         : BorderImageLengthBox(1.0);
        } else {
            STARFISH_ASSERT(kind == CSSStyleValuePair::ValueListKind);
            const auto& values = *newCssValue.multiValue();
            box = resolveBorderImageBox(values, values.size(), key);
        }
        if (outset) {
            style->setBorderImageOutsets(box);
        } else {
            style->setBorderImageWidths(box);
        }
        break;
    }
    case CSSStyleValuePair::KeyKind::BorderCollapse:
        // separate | collapse | initial | inherit

        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->m_inheritedStyles.m_borderCollapse =
                parentStyle->m_inheritedStyles.m_borderCollapse;
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->m_inheritedStyles.m_borderCollapse =
                BorderCollapseValue::SeparateBorderCollapseValue;
            break;
        default:
            STARFISH_ASSERT(
                CSSStyleValuePair::ValueKind::BorderCollapseValueKind == kind);
            style->m_inheritedStyles.m_borderCollapse =
                newCssValue.borderCollapseValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::BorderSpacing: {
        auto spacing = resolveBorderSpacing(newCssValue, parentStyle);
        style->setHorizontalBorderSpacing(spacing.width());
        style->setVerticalBorderSpacing(spacing.height());
        break;
    }
    case CSSStyleValuePair::KeyKind::CaptionSide:
        // top | bottom | initial | inherit
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->m_inheritedStyles.m_captionSide =
                parentStyle->m_inheritedStyles.m_captionSide;
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->m_inheritedStyles.m_captionSide =
                CaptionSideValue::TopCaptionSideValue;
            break;
        default:
            STARFISH_ASSERT(
                CSSStyleValuePair::ValueKind::CaptionSideValueKind == kind);
            style->m_inheritedStyles.m_captionSide =
                newCssValue.captionSideValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::EmptyCells:
        // show | hide | initial | inherit
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->m_inheritedStyles.m_emptyCells =
                parentStyle->m_inheritedStyles.m_emptyCells;
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->m_inheritedStyles.m_emptyCells =
                EmptyCellsValue::ShowEmptyCellsValue;
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::EmptyCellsValueKind ==
                            kind);
            style->m_inheritedStyles.m_emptyCells =
                newCssValue.emptyCellsValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::LineHeight:
        // <normal> | number | length | percentage | inherit
        if (isInheritOrUnset(kind)) {
            style->setLineHeight(parentStyle->lineHeight());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial ||
                   kind == CSSStyleValuePair::ValueKind::Normal) {
            // The compute value should be 'normal'.
            // https://developer.mozilla.org/ko/docs/Web/CSS/line-height.
            style->setLineHeight(Length(Length::Percent, -100));
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            // The computed value should be same as the specified value.
            style->setLineHeight(
                Length(Length::InheritableNumber, newCssValue.numberValue()));
        } else {
            Optional<Length> length =
                LengthUtil::convertValueToLength(kind, newCssValue.value());
            if (length.hasValue()) {
                auto value = length.getValue();
                if (value.isCalc() &&
                    value.calcData()->calcValueType().m_type ==
                        CalcValueType::ValueKind::kNumber) {
                    // The computed value should be same as the specified
                    // value.
                    style->setLineHeight(
                        Length(Length::InheritableNumber,
                               value.calcData()->specifiedValue(0, element)));
                } else {
                    style->setLineHeight(length.getValue());
                }
            } else {
                style->setLineHeight(Length(Length::Percent, -100));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::LineClamp:
        if (kind == CSSStyleValuePair::ValueKind::None) {
            style->setLineClamp(0);
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            style->setLineClamp(newCssValue.numberValue());
        }
        break;
#define APPLY_BORDER_SIDE(Side)                                             \
    case CSSStyleValuePair::Border##Side##Style:                            \
        if (!element->isHTMLTableElement() ||                               \
            style->pseudoType() == PseudoElementNone) {                     \
            style->setBorder##Side##Style(resolveBorderStyle(               \
                newCssValue, parentStyle, BorderSide::Side));               \
        }                                                                   \
        break;                                                              \
    case CSSStyleValuePair::Border##Side##Width: {                          \
        auto width =                                                        \
            resolveBorderWidth(newCssValue, parentStyle, BorderSide::Side); \
        if (width.hasValue()) {                                             \
            style->setBorder##Side##Width(width.getValue());                \
        }                                                                   \
        break;                                                              \
    }                                                                       \
    case CSSStyleValuePair::Border##Side##Color: {                          \
        auto color =                                                        \
            resolveBorderColor(newCssValue, parentStyle, BorderSide::Side); \
        if (color.hasValue()) {                                             \
            style->setBorder##Side##Color(color.getValue());                \
        } else {                                                            \
            style->clearBorder##Side##Color();                              \
        }                                                                   \
        break;                                                              \
    }
        APPLY_BORDER_SIDE(Top)
        APPLY_BORDER_SIDE(Right)
        APPLY_BORDER_SIDE(Bottom)
        APPLY_BORDER_SIDE(Left)
        APPLY_BORDER_SIDE(BlockStart)
        APPLY_BORDER_SIDE(BlockEnd)
        APPLY_BORDER_SIDE(InlineStart)
        APPLY_BORDER_SIDE(InlineEnd)
#undef APPLY_BORDER_SIDE
    case CSSStyleValuePair::KeyKind::BorderBlockStart: {
        // Generally, shorthand properties are divided into longhand
        // properties and registered in cssvalues. so, there is no need to
        // directly handle it. But not in this case.
        // to handle special case for color of border-block-start, marks that it
        // is derived from a shorthand. But it still don't need to apply this
        // value directly to computed style.
        style->setBorderBlockStartFromShorthand(true);
    } break;
    case CSSStyleValuePair::KeyKind::BorderBlockEnd: {
        style->setBorderBlockEndFromShorthand(true);
    } break;
    case CSSStyleValuePair::KeyKind::BorderInlineStart: {
        style->setBorderInlineStartFromShorthand(true);
    } break;
    case CSSStyleValuePair::KeyKind::BorderInlineEnd: {
        style->setBorderInlineEndFromShorthand(true);
    } break;
#define APPLY_NON_INHERITED_LENGTH(Property, getter, resolve)   \
    case CSSStyleValuePair::Property:                           \
        markIfInherited();                                      \
        style->set##Property(kind == CSSStyleValuePair::Inherit \
                                 ? parentStyle->getter          \
                                 : resolve(newCssValue));       \
        break;
        APPLY_NON_INHERITED_LENGTH(Top, top(), resolveInset)
        APPLY_NON_INHERITED_LENGTH(Right, right(), resolveInset)
        APPLY_NON_INHERITED_LENGTH(Bottom, bottom(), resolveInset)
        APPLY_NON_INHERITED_LENGTH(Left, left(), resolveInset)
        APPLY_NON_INHERITED_LENGTH(MarginTop, margin().top(), resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginRight, margin().right(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginBottom, margin().bottom(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginLeft, margin().left(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginBlockStart, marginBlockStart(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginBlockEnd, marginBlockEnd(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginInlineStart, marginInlineStart(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(MarginInlineEnd, marginInlineEnd(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingTop, padding().top(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingRight, padding().right(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingBottom, padding().bottom(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingLeft, padding().left(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingBlockStart, paddingBlockStart(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingBlockEnd, paddingBlockEnd(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingInlineStart, paddingInlineStart(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(PaddingInlineEnd, paddingInlineEnd(),
                                   resolveBoxSpacing)
        APPLY_NON_INHERITED_LENGTH(X, x(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(Y, y(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(X1, x1(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(Y1, y1(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(X2, x2(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(Y2, y2(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(R, r(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(CX, cx(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(CY, cy(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(RX, rx(), resolveSVGGeometryLength)
        APPLY_NON_INHERITED_LENGTH(RY, ry(), resolveSVGGeometryLength)
#undef APPLY_NON_INHERITED_LENGTH
    case CSSStyleValuePair::KeyKind::Opacity:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setOpacity(parentStyle->opacity());
        } else if (isInitialOrUnset(kind)) {
            style->setOpacity(1.0);
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            float beforeClip = newCssValue.numberValue();
            style->setOpacity(
                beforeClip < 0 ? 0 : (beforeClip > 1.0 ? 1.0 : beforeClip));
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::OverflowX:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_overflowX = parentStyle->overflowX();
        } else if (isInitialOrUnset(kind)) {
            style->m_overflowX = OverflowValue::VisibleOverflow;
        } else {
            style->m_overflowX = newCssValue.overflowValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::OverflowY:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_overflowY = parentStyle->overflowY();
        } else if (isInitialOrUnset(kind)) {
            style->m_overflowY = OverflowValue::VisibleOverflow;
        } else {
            style->m_overflowY = newCssValue.overflowValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::Visibility:
        if (isInheritOrUnset(kind)) {
            style->m_inheritedStyles.m_visibility = parentStyle->visibility();
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->m_inheritedStyles.m_visibility =
                VisibilityValue::VisibleVisibilityValue;
        } else {
            style->m_inheritedStyles.m_visibility =
                newCssValue.visibilityValue();
        }
        break;
    case CSSStyleValuePair::KeyKind::ZIndex:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setZIndex(parentStyle->zIndex());
            style->m_zIndexSpecifiedByUser = false;
            markIfInherited();
        } else if (isInitialOrUnset(kind) ||
                   kind == CSSStyleValuePair::ValueKind::Auto) {
            style->setZIndex(0);
            style->m_zIndexSpecifiedByUser = false;
        } else {
            style->setZIndex(newCssValue.int32Value());
            style->m_zIndexSpecifiedByUser = true;
        }
        break;
    case CSSStyleValuePair::KeyKind::Transform:
        style->clearTransform();
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            if (parentStyle->transforms()) {
                style->setTransform(parentStyle->transforms());
            }
            markIfInherited();
        } else if (isInitialOrUnset(kind) ||
                   kind == CSSStyleValuePair::ValueKind::None) {
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::TransformFunctions);
            CSSTransformFunctions* funcs = newCssValue.transformValue();
            funcs->toTransformDataGroup(element, style);
        }
        break;
    case CSSStyleValuePair::KeyKind::TransformOrigin:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setTransformOrigin(parentStyle->transformOrigin());
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->setTransformOriginValue(Length(Length::Percent, 0.5f),
                                           Length(Length::Percent, 0.5f),
                                           Length(Length::Fixed, 0.f));
        } else if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            Length xAxis, yAxis, zAxis;

            xAxis = Length(Length::Percent, 0.5f);
            yAxis = Length(Length::Percent, 0.5f);
            zAxis = Length(Length::Fixed, 0.f);

            for (unsigned int i = 0; i < std::min(list->size(), (size_t)2);
                 i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() ==
                    CSSStyleValuePair::ValueKind::SideValueKind) {
                    if (item.sideValue() == SideValue::LeftSideValue) {
                        xAxis = Length(Length::Percent, 0.0f);
                    } else if (item.sideValue() == SideValue::RightSideValue) {
                        xAxis = Length(Length::Percent, 1.0f);
                    } else if (item.sideValue() == SideValue::CenterSideValue) {
                    } else if (item.sideValue() == SideValue::TopSideValue) {
                        yAxis = Length(Length::Percent, 0.0f);
                    } else if (item.sideValue() == SideValue::BottomSideValue) {
                        yAxis = Length(Length::Percent, 1.0f);
                    }
                } else {
                    if (i == 0) {
                        Optional<Length> nXAxis =
                            LengthUtil::convertValueToLength(item.valueKind(),
                                                             item.value());
                        if (nXAxis.hasValue()) {
                            xAxis = nXAxis.getValue();
                        }
                    } else {
                        Optional<Length> nYAxis =
                            LengthUtil::convertValueToLength(item.valueKind(),
                                                             item.value());
                        if (nYAxis.hasValue()) {
                            yAxis = nYAxis.getValue();
                        }
                    }
                }
            }

            if (list->size() == 3) {
                Optional<Length> nZAxis = LengthUtil::convertValueToLength(
                    (*list)[2].valueKind(), (*list)[2].value());
                if (nZAxis.hasValue()) {
                    zAxis = nZAxis.getValue();
                }
            }

            style->setTransformOriginValue(xAxis, yAxis, zAxis);
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }

        break;
    case CSSStyleValuePair::KeyKind::UnicodeBidi:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_unicodeBidi = parentStyle->m_unicodeBidi;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_unicodeBidi = UnicodeBidiValue::NormalUnicodeBidiValue;
        } else if (kind == CSSStyleValuePair::ValueKind::UnicodeBidiValueKind) {
            style->setUnicodeBidi(newCssValue.unicodeBidiValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::BoxSizing:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->m_boxSizing = parentStyle->m_boxSizing;
            markIfInherited();
        } else if (isInitialOrUnset(kind)) {
            style->m_boxSizing = BoxSizingValue::ContentBoxBoxSizingValue;
        } else if (kind == CSSStyleValuePair::ValueKind::BoxSizingValueKind) {
            style->setBoxSizing(newCssValue.boxSizingValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::BoxOrient:
        if (isInitialOrUnset(kind)) {
            style->m_boxOrient = BoxOrientValue::HorizontalBoxOrientValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_boxOrient = parentStyle->m_boxOrient;
        } else if (kind == CSSStyleValuePair::ValueKind::BoxOrientValueKind) {
            style->setBoxOrient(newCssValue.boxOrientValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::Content:
        // Initial value is normal and it computes to 'none' for the
        // :before and :after pseudo-elements.
        style->clearContent();
        if (kind == CSSStyleValuePair::ValueKind::Initial ||
            isInheritOrUnset(kind)) {
            markIfInherited();
        } else {
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::ValueListKind);
            ValueList* list = newCssValue.multiValue();
            for (unsigned int i = 0; i < list->size(); i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() == CSSStyleValuePair::ValueKind::None ||
                    item.valueKind() == CSSStyleValuePair::ValueKind::Normal) {
                    return;
                } else if (item.valueKind() ==
                           CSSStyleValuePair::ValueKind::UrlValueKind) {
                    style->setContentImage(item.urlValue(origin));
                } else if (item.valueKind() ==
                           CSSStyleValuePair::ValueKind::StringValueKind) {
                    style->setContentText(item.stringValue());
                } else if (item.valueKind() ==
                           CSSStyleValuePair::ValueKind::Attr) {
                    Optional<String*> attrValue = element->getAttribute(
                        element->document()->createAttributeName(
                            item.attrValue()));
                    if (attrValue.hasValue()) {
                        style->setContentText(attrValue.getValue());
                    }
                    style->m_styleDamageSource =
                        (StyleDamageSource)(style->m_styleDamageSource |
                                            StyleDamageFromAttribute);

                    m_ruleSetAttrFilter.push_back(
                        element->document()
                            ->createAttributeName(item.attrValue())
                            .localNameAtomic());
                } else if (item.valueKind() == CSSStyleValuePair::ValueKind::
                                                   CounterFunctionValueKind) {
                    CSSCounterFunction* v = item.counterFunctionValue();
                    Optional<String*> sp = v->separator();
                    Optional<AtomicString> counterName = v->style();
                    const CounterStyle* counter = nullptr;
                    if (counterName.hasValue()) {
                        counter = CounterStyle::getKnownCounter(
                            counterName.getValue().string());
                    }
                    if (!counter) {
                        counter = CounterStyle::getDecimalCounter();
                    }
                    if (sp.hasValue()) {
                        style->setContentCounters(v->name(), sp.getValue(),
                                                  counter);
                    } else {
                        style->setContentCounter(v->name(), counter);
                    }
                } else if (item.valueKind() ==
                           CSSStyleValuePair::ValueKind::QuoteValueKind) {
                    style->setContentQuote(item.quoteValue());
                } else {
                    STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
                }
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::FlexDirection:
        if (isInitialOrUnset(kind)) {
            style->m_flexDirection = FlexDirectionValue::RowFlexDirectionValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_flexDirection = parentStyle->m_flexDirection;
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::FlexDirectionValueKind) {
            style->setFlexDirection(newCssValue.flexDirectionValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FlexWrap:
        if (isInitialOrUnset(kind)) {
            style->m_flexWrap = FlexWrapValue::NoWrapFlexWrapValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_flexWrap = parentStyle->m_flexWrap;
        } else if (kind == CSSStyleValuePair::ValueKind::FlexWrapValueKind) {
            style->setFlexWrap(newCssValue.flexWrapValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::Order:
        if (isInitialOrUnset(kind)) {
            style->setOrder(0);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setOrder(parentStyle->order());
        } else if (kind == CSSStyleValuePair::ValueKind::Int32) {
            style->setOrder(newCssValue.int32Value());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::JustifyContent:
        if (isInitialOrUnset(kind)) {
            style->m_justifyContent =
                JustifyContentValue::NormalJustifyContentValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_justifyContent = parentStyle->m_justifyContent;
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::JustifyContentValueKind) {
            style->setJustifyContent(newCssValue.justifyContentValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::AlignItems:
        if (isInitialOrUnset(kind)) {
            style->m_alignItems = AlignItemValue::StretchAlignItemValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_alignItems = parentStyle->m_alignItems;
        } else if (kind == CSSStyleValuePair::ValueKind::AlignItemValueKind) {
            style->setAlignItems(newCssValue.alignItemValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::AlignSelf:
        if (isInitialOrUnset(kind) ||
            kind == CSSStyleValuePair::ValueKind::Auto) {
            style->m_alignSelfSpecifiedByUser = false;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_alignSelfSpecifiedByUser = false;
            style->m_alignSelf = parentStyle->m_alignSelf;
        } else if (kind == CSSStyleValuePair::ValueKind::AlignItemValueKind) {
            style->m_alignSelfSpecifiedByUser = true;
            style->setAlignSelf(newCssValue.alignItemValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::JustifyItems:
        if (isInitialOrUnset(kind)) {
            style->m_justifyItems = AlignItemValue::StretchAlignItemValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_justifyItems = parentStyle->m_justifyItems;
        } else if (kind == CSSStyleValuePair::ValueKind::AlignItemValueKind) {
            style->setJustifyItems(newCssValue.alignItemValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::JustifySelf:
        if (isInitialOrUnset(kind) ||
            kind == CSSStyleValuePair::ValueKind::Auto) {
            style->m_justifySelfSpecifiedByUser = false;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_justifySelfSpecifiedByUser = false;
            style->m_justifySelf = parentStyle->m_justifySelf;
        } else if (kind == CSSStyleValuePair::ValueKind::AlignItemValueKind) {
            style->m_justifySelfSpecifiedByUser = true;
            style->setJustifySelf(newCssValue.alignItemValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::AlignContent:
        if (isInitialOrUnset(kind)) {
            style->m_alignContent = AlignContentValue::StretchAlignContentValue;
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->m_alignContent = parentStyle->m_alignContent;
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::AlignContentValueKind) {
            style->setAlignContent(newCssValue.alignContentValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FlexGrow:
        if (isInitialOrUnset(kind)) {
            style->setFlexGrow(0);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setFlexGrow(parentStyle->flexGrow());
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            style->setFlexGrow(newCssValue.numberValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FlexShrink:
        if (isInitialOrUnset(kind)) {
            style->setFlexShrink(1);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setFlexShrink(parentStyle->flexShrink());
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            style->setFlexShrink(newCssValue.numberValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FlexBasis:
        if (isInitialOrUnset(kind) ||
            kind == CSSStyleValuePair::ValueKind::Auto) {
            style->setFlexBasis(FlexBasisData());
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setFlexBasis(parentStyle->flexBasis());
        } else if (kind == CSSStyleValuePair::ValueKind::FlexBasisValueKind) {
            style->setFlexBasis(FlexBasisData(FlexBasisData::Width));
        } else if (kind == CSSStyleValuePair::ValueKind::Length) {
            Length length = newCssValue.cssLengthValue().toLength();
            if (length.isAuto()) {
                style->setFlexBasis(FlexBasisData(FlexBasisData::Width));
            } else {
                style->setFlexBasis(
                    FlexBasisData(FlexBasisData::Width, length));
            }
        } else if (kind == CSSStyleValuePair::ValueKind::Percentage) {
            Length length =
                Length(Length::Percent, newCssValue.percentageValue());
            style->setFlexBasis(FlexBasisData(FlexBasisData::Width, length));
        } else if (kind == CSSStyleValuePair::ValueKind::CalcValueKind) {
            Optional<Length> maybeLength =
                LengthUtil::convertValueToLength(kind, newCssValue.value());
            if (maybeLength) {
                style->setFlexBasis(
                    FlexBasisData(FlexBasisData::Width, maybeLength.value()));
            } else {
                style->setFlexBasis(FlexBasisData(FlexBasisData::Width,
                                                  Length(Length::Fixed, 0)));
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::Fill:
        if (isInheritOrUnset(kind)) {
            style->setFill(parentStyle->fill());
        } else {
            style->setFill(resolveSVGPaint(element, newCssValue));
        }
        break;
    case CSSStyleValuePair::KeyKind::FillRule:
        if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setFillRule(FillRuleValue::FillRuleNonZero);
        } else if (isInheritOrUnset(kind)) {
            style->setFillRule(parentStyle->fillRule());
        } else if (kind == CSSStyleValuePair::ValueKind::FillRuleValueKind) {
            style->setFillRule(newCssValue.fillRuleValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::FillOpacity:
        if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setFillOpacity(1);
        } else if (isInheritOrUnset(kind)) {
            style->setFillOpacity(parentStyle->fillOpacity());
        } else if (kind == CSSStyleValuePair::ValueKind::Number) {
            style->setFillOpacity(newCssValue.numberValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::StopColor:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::None:
            style->setStopColor(new StylePaintData(Unit::Color(0, 0, 0, 0xff)));
            break;
        case CSSStyleValuePair::ValueKind::ColorValueKind:
            style->setStopColor(new StylePaintData(newCssValue.colorValue()));
            break;
        case CSSStyleValuePair::ValueKind::NamedColorValueKind:
            style->setStopColor(new StylePaintData(
                NamedColor::namedColorToColor(newCssValue.namedColorValue())));
            break;
        default:
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::StopOpacity: {
        CSSStyleValuePair::ValueKind valueKind = kind;
        if ((valueKind == CSSStyleValuePair::ValueKind::Inherit) ||
            (valueKind == CSSStyleValuePair::ValueKind::Unset) ||
            (valueKind == CSSStyleValuePair::ValueKind::Initial)) {
            style->setStopOpacity(1.0);
        } else if (valueKind == CSSStyleValuePair::ValueKind::Number) {
            float rawValue = newCssValue.numberValue();
            style->setStopOpacity(
                rawValue < 0 ? 0 : (rawValue > 1.0 ? 1.0 : rawValue));
        } else if (valueKind == CSSStyleValuePair::ValueKind::Percentage) {
            float rawValue = newCssValue.percentageValue();
            style->setStopOpacity(
                rawValue < 0 ? 0 : (rawValue > 1.0 ? 1.0 : rawValue));
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
    } break;
    case CSSStyleValuePair::KeyKind::Stroke:
        if (isInheritOrUnset(kind)) {
            style->setStroke(parentStyle->stroke());
        } else {
            style->setStroke(resolveSVGPaint(element, newCssValue));
        }
        break;
    case CSSStyleValuePair::KeyKind::StrokeWidth:
        if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setStrokeWidth(Length(Length::Fixed, 1));
        } else if (isInheritOrUnset(kind)) {
            style->setStrokeWidth(parentStyle->strokeWidth());
        } else {
            style->setStrokeWidth(resolveLengthOrAuto(newCssValue));
        }
        break;
    case CSSStyleValuePair::KeyKind::D:
        if (isInitialOrUnset(kind)) {
            style->setD(String::emptyString);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setD(parentStyle->d());
            markIfInherited();
        } else {
            style->setD(newCssValue.pathFunctionValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::ObjectFit:
        if (isInitialOrUnset(kind)) {
            style->setObjectFit(ObjectFitValue::FillObjectFitValue);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setObjectFit(parentStyle->objectFit());
            markIfInherited();
        } else if (kind == CSSStyleValuePair::ValueKind::ObjectFitValueKind) {
            style->setObjectFit(newCssValue.objectFitValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::ObjectPosition:
        if (isInheritOrUnset(kind)) {
            style->setObjectPosition(parentStyle->objectPositionX(),
                                     parentStyle->objectPositionY());
            markIfInherited();
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setObjectPosition(Length(Length::Percent, 0.5f),
                                     Length(Length::Percent, 0.5f));
        } else if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            Length x, y;

            x = Length(Length::Percent, 0.5f);
            y = Length(Length::Percent, 0.5f);

            for (unsigned int i = 0; i < std::min(list->size(), (size_t)2);
                 i++) {
                const CSSStyleValuePair& item = (*list)[i];
                if (item.valueKind() ==
                    CSSStyleValuePair::ValueKind::SideValueKind) {
                    if (item.sideValue() == SideValue::LeftSideValue) {
                        x = Length(Length::Percent, 0.0f);
                    } else if (item.sideValue() == SideValue::RightSideValue) {
                        x = Length(Length::Percent, 1.0f);
                    } else if (item.sideValue() == SideValue::CenterSideValue) {
                    } else if (item.sideValue() == SideValue::TopSideValue) {
                        y = Length(Length::Percent, 0.0f);
                    } else if (item.sideValue() == SideValue::BottomSideValue) {
                        y = Length(Length::Percent, 1.0f);
                    }
                } else if (item.valueKind() ==
                           CSSStyleValuePair::ValueKind::ValuePairKind) {
                    const CSSStyleValuePair& first = item.pairValue()->first();
                    const CSSStyleValuePair& second =
                        item.pairValue()->second();
                    if (first.valueKind() ==
                        CSSStyleValuePair::ValueKind::SideValueKind) {
                        if (i == 0) {
                            if (first.sideValue() == SideValue::LeftSideValue) {
                                Optional<Length> nX =
                                    LengthUtil::convertValueToLength(
                                        second.valueKind(), second.value());
                                if (nX.hasValue()) {
                                    x = nX.getValue();
                                }
                            } else if (first.sideValue() ==
                                       SideValue::RightSideValue) {
                                Optional<Length> nX =
                                    farSideOffsetToLength(second);
                                if (nX.hasValue()) {
                                    x = nX.getValue();
                                }
                            }
                        } else {
                            if (first.sideValue() == SideValue::TopSideValue) {
                                Optional<Length> nY =
                                    LengthUtil::convertValueToLength(
                                        second.valueKind(), second.value());
                                if (nY.hasValue()) {
                                    y = nY.getValue();
                                }
                            } else if (first.sideValue() ==
                                       SideValue::BottomSideValue) {
                                Optional<Length> nY =
                                    farSideOffsetToLength(second);
                                if (nY.hasValue()) {
                                    y = nY.getValue();
                                }
                            }
                        }
                    }
                } else {
                    if (i == 0) {
                        Optional<Length> nX = LengthUtil::convertValueToLength(
                            item.valueKind(), item.value());
                        if (nX.hasValue()) {
                            x = nX.getValue();
                        }
                    } else {
                        Optional<Length> nY = LengthUtil::convertValueToLength(
                            item.valueKind(), item.value());
                        if (nY.hasValue()) {
                            y = nY.getValue();
                        }
                    }
                }
            }

            style->setObjectPosition(x, y);
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::OutlineWidth:
        if (kind == CSSStyleValuePair::Inherit) {
            parentStyle->markSomeNonInheritMemberExplicitlyInherited(key);
            style->setOutlineWidth(parentStyle->outlineWidth());
        } else {
            auto width = resolveLineWidth(newCssValue, 2);
            if (width.hasValue()) {
                style->setOutlineWidth(width.getValue());
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::OutlineColor:
        if (isInitialOrUnset(kind)) {
            if (style->hasRareComputeStyleData()) {
                OutlineData* outline =
                    style->rareComputedStyleData()->outline();
                if (outline) {
                    outline->border().clearColor();
                }
            }
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setOutlineColor(parentStyle->outlineColor());
        } else if (kind == CSSStyleValuePair::ValueKind::ColorValueKind) {
            style->setOutlineColor(newCssValue.colorValue());
        } else if (kind == CSSStyleValuePair::ValueKind::NamedColorValueKind) {
            if (newCssValue.namedColorValue() == NamedColor::currentColor) {
                if (style->hasRareComputeStyleData()) {
                    OutlineData* outline =
                        style->rareComputedStyleData()->outline();
                    if (outline) {
                        outline->border().clearColor();
                    }
                }
            } else {
                style->setOutlineColor(NamedColor::namedColorToColor(
                    newCssValue.namedColorValue()));
            }
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::OutlineStyle:
        if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setOutlineStyle(parentStyle->outlineStyle());
        } else if (isInitialOrUnset(kind)) {
            style->setOutlineStyle(BorderStyleValue::NoneBorderStyleValue);
        } else if (kind == CSSStyleValuePair::ValueKind::BorderStyleValueKind) {
            style->setOutlineStyle(newCssValue.borderStyleValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::OutlineOffset:
        if (isInitialOrUnset(kind)) {
            style->setOutlineOffset(Length(Length::Fixed, 0));
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            markIfInherited();
            style->setOutlineOffset(parentStyle->outlineOffset());
        } else if (kind == CSSStyleValuePair::ValueKind::Length) {
            style->setOutlineOffset(newCssValue.lengthValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;
    case CSSStyleValuePair::KeyKind::TextTransform:
        if (isInitialOrUnset(kind)) {
            style->setTextTransform(NoneTextTransformValue);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setTextTransform(parentStyle->textTransform());
        } else if (kind ==
                   CSSStyleValuePair::ValueKind::TextTransformValueKind) {
            style->setTextTransform(newCssValue.textTransformValue());
        } else {
            STARFISH_RELEASE_ASSERT_SHOULD_NOT_BE_HERE();
        }
        break;

#define APPLY_CORNER_RADIUS(Corner, corner)                                \
    case CSSStyleValuePair::Border##Corner##Radius: {                      \
        auto radius =                                                      \
            resolveCornerRadius(newCssValue, parentStyle,                  \
                                &BorderRadiusData::m_##corner##Horizontal, \
                                &BorderRadiusData::m_##corner##Vertical);  \
        style->setBorder##Corner##Radius(radius.width(), radius.height()); \
        break;                                                             \
    }
        APPLY_CORNER_RADIUS(TopLeft, topLeft)
        APPLY_CORNER_RADIUS(TopRight, topRight)
        APPLY_CORNER_RADIUS(BottomRight, bottomRight)
        APPLY_CORNER_RADIUS(BottomLeft, bottomLeft)
#undef APPLY_CORNER_RADIUS
    case CSSStyleValuePair::KeyKind::Clip:
        if (kind == CSSStyleValuePair::ValueKind::RectValueKind) {
            style->setClip(newCssValue.clip());
        } else if (isInitialOrUnset(kind)) {
            style->setClip(nullptr);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setClip(parentStyle->clip());
            markIfInherited();
        } else if (kind == CSSStyleValuePair::ValueKind::Auto) {
            style->setClip(nullptr);
        }
        break;
    case CSSStyleValuePair::KeyKind::ClipPath:
        if (kind == CSSStyleValuePair::ValueKind::UrlValueKind) {
            style->setClipPath(newCssValue.urlStringValue());
        } else if (isInitialOrUnset(kind)) {
            style->setClipPath(String::emptyString);
        } else if (kind == CSSStyleValuePair::ValueKind::Inherit) {
            style->setClipPath(String::emptyString);
            markIfInherited();
        } else if (kind == CSSStyleValuePair::ValueKind::Auto) {
            style->setClipPath(String::emptyString);
        }
        break;
    case CSSStyleValuePair::KeyKind::ListStyleType:
        if (isInheritOrUnset(kind)) {
            style->setListStyleType(parentStyle->listStyleData().typeData());
        } else if (kind == CSSStyleValuePair::None) {
            style->setListStyleType(CounterStyle::getNoneCounter());
        } else if (kind == CSSStyleValuePair::Initial) {
            style->setListStyleType(CounterStyle::getDiscCounter());
        } else if (kind == CSSStyleValuePair::AtomicStringValueKind) {
            const AtomicString& counterName = newCssValue.atomicStringValue();
            auto counterStyle =
                CounterStyle::getKnownCounter(counterName.string());
            if (counterStyle) {
                style->setListStyleType(counterStyle);
            } else {
                style->setListStyleType(CounterStyle::getDecimalCounter());
            }
        } else {
            style->setListStyleType(newCssValue.stringValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::ListStyleImage:
        if (isInheritOrUnset(kind)) {
            style->setListStyleImage(parentStyle->listStyleData().image());
        } else if ((kind == CSSStyleValuePair::ValueKind::Initial) ||
                   (kind == CSSStyleValuePair::ValueKind::None)) {
            style->setListStyleImage(String::emptyString);
        } else {
            style->setListStyleImage(newCssValue.urlValue(origin));
        }
        break;
    case CSSStyleValuePair::KeyKind::ListStylePosition:
        if (isInheritOrUnset(kind)) {
            style->setListStylePosition(parentStyle->listStylePosition());
        } else if (kind == CSSStyleValuePair::ValueKind::Initial) {
            style->setListStylePosition(
                ListStylePositionValue::ListStylePositionOutside);
        } else {
            style->setListStylePosition(newCssValue.listStylePositionValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::UserSelect:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            style->setUserSelect(parentStyle->userSelect());
            markIfInherited();
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Unset:
        case CSSStyleValuePair::ValueKind::Auto:
            style->setUserSelect(UserSelectValue::NoneUserSelectValue);
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::UserSelectValueKind ==
                            kind);
            style->setUserSelect(newCssValue.userSelectValue());
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::Hyphens:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setHyphens(parentStyle->hyphens());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Auto:
            style->setHyphens(HyphensValue::NoneHyphensValue);
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::HyphensValueKind ==
                            kind);
            style->setHyphens(newCssValue.hyphensValue());
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::LineBreak:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            markIfInherited();
            style->setLineBreak(parentStyle->lineBreak());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Auto:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setLineBreak(LineBreakValue::NormalLineBreakValue);
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::LineBreakValueKind ==
                            kind);
            style->setLineBreak(newCssValue.lineBreakValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::WordBreak:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setWordBreak(parentStyle->wordBreak());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->setWordBreak(WordBreakValue::NormalWordBreakValue);
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::WordBreakValueKind ==
                            kind);
            style->setWordBreak(newCssValue.wordBreakValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::Appearance:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setAppearance(parentStyle->appearance());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->setAppearance(AppearanceValue::AutoAppearanceValue);
            break;
        default:
            STARFISH_ASSERT(CSSStyleValuePair::ValueKind::AppearanceValueKind ==
                            kind);
            style->setAppearance(newCssValue.appearanceValue());
        }
        break;
    case CSSStyleValuePair::KeyKind::GridTemplateColumns:
        if (kind == CSSStyleValuePair::ValueKind::GridTemplateUnits) {
            style->setGridTemplateColumns(newCssValue.gridTemplateUnits());
        }
        break;
    case CSSStyleValuePair::KeyKind::GridTemplateRows:
        if (kind == CSSStyleValuePair::ValueKind::GridTemplateUnits) {
            style->setGridTemplateRows(newCssValue.gridTemplateUnits());
        }
        break;
    case CSSStyleValuePair::KeyKind::CaretColor:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setCaretColor(parentStyle->caretColor());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->setCaretColor(Unit::Color(0, 0, 0, 255));
            break;
        case CSSStyleValuePair::ValueKind::ColorValueKind:
            style->setCaretColor(newCssValue.colorValue());
            break;
        default:
            STARFISH_ASSERT(kind ==
                            CSSStyleValuePair::ValueKind::NamedColorValueKind);
            if (newCssValue.namedColorValue() ==
                NamedColor::NamedColorValue::currentColor) {
                style->ensureInheritedRareData()->m_caretColor =
                    parentStyle->ensureInheritedRareData()->m_caretColor;
            } else {
                style->setCaretColor(NamedColor::namedColorToColor(
                    newCssValue.namedColorValue()));
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::CounterReset:
    case CSSStyleValuePair::KeyKind::CounterIncrement:
        applyCounterList(style, parentStyle, newCssValue);
        break;
    case CSSStyleValuePair::KeyKind::GridColumnStart:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::StringValueKind:
            style->setGridColumnStart(newCssValue.stringValue());
            break;
        default:
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::GridColumnEnd:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::StringValueKind:
            style->setGridColumnEnd(newCssValue.stringValue());
            break;
        default:
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::GridRowStart:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::StringValueKind:
            style->setGridRowStart(newCssValue.stringValue());
            break;
        default:
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::GridRowEnd:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::StringValueKind:
            style->setGridRowEnd(newCssValue.stringValue());
            break;
        default:
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::GridGap:
        if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            ValueList* list = newCssValue.multiValue();
            if (list->size() == 1) {
                CSSLength length = list->at(0).cssLengthValue();
                style->setRowGap(length.toLength());
                style->setColumnGap(length.toLength());
            } else if (list->size() == 2) {
                CSSLength row = list->at(0).cssLengthValue();
                CSSLength column = list->at(1).cssLengthValue();

                style->setRowGap(row.toLength());
                style->setColumnGap(column.toLength());
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::GridTemplateAreas:
        style->resetGridTemplateAreas();
        if (kind == CSSStyleValuePair::ValueKind::GridTemplateAreasValueKind) {
            style->setGridTemplateAreas(newCssValue.gridTemplateAreas());
        }
        break;
    case CSSStyleValuePair::KeyKind::GridArea:
        if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            auto list = newCssValue.multiValue();
            if (list) {
                style->setGridRowStart(list->at(0).stringValue());
                style->setGridColumnStart(list->at(1).stringValue());
                style->setGridRowEnd(list->at(2).stringValue());
                style->setGridColumnEnd(list->at(3).stringValue());
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::GridRow:
        if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            auto list = newCssValue.multiValue();
            if (list) {
                style->setGridRowStart(list->at(0).stringValue());
                style->setGridRowEnd(list->at(1).stringValue());
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::GridColumn:
        if (kind == CSSStyleValuePair::ValueKind::ValueListKind) {
            auto list = newCssValue.multiValue();
            if (list) {
                style->setGridColumnStart(list->at(0).stringValue());
                style->setGridColumnEnd(list->at(1).stringValue());
            }
        }
        break;
    case CSSStyleValuePair::KeyKind::WillChange:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            markIfInherited();
            style->setWillChange(parentStyle->willChange());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::Auto:
            style->setWillChange(nullptr);
            break;
        default:
            ValueList* list = newCssValue.multiValue();
            size_t size = list->size();
            auto willChangeData = new WillChangeData();
            for (size_t i = 0; i < size; i++) {
                const AtomicString& item = list->at(i).atomicStringValue();
                if (item.string()->equals("contents")) {
                    willChangeData->setContents();
                    continue;
                }
                if (item.string()->equals("scroll-position")) {
                    willChangeData->setScrollPosition();
                    continue;
                }

                if (item.string()->equals("transform")) {
                    willChangeData->setTransform();
                }

                if (item.string()->equals("opacity")) {
                    willChangeData->setOpacity();
                }

                willChangeData->push_back(item);
            }
            style->setWillChange(willChangeData);
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::BoxDecorationBreak:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
        case CSSStyleValuePair::ValueKind::Unset:
            markIfInherited();
            style->setBoxDecorationBreak(parentStyle->boxDecorationBreak());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
            style->setBoxDecorationBreak(SliceBoxDecorationBreakValue);
            break;
        default:
            style->setBoxDecorationBreak(newCssValue.boxDecorationBreakValue());
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::Filter:
        switch (kind) {
        case CSSStyleValuePair::ValueKind::Inherit:
            markIfInherited();
            style->setFilter(parentStyle->filter());
            break;
        case CSSStyleValuePair::ValueKind::Initial:
        case CSSStyleValuePair::ValueKind::None:
        case CSSStyleValuePair::ValueKind::Unset:
            style->setFilter(nullptr);
            break;
        case CSSStyleValuePair::ValueKind::ValueListKind:
            style->setFilter(FilterFunctions::create(newCssValue));
            break;
        default:
            break;
        }
        break;
    case CSSStyleValuePair::KeyKind::Unknown:
        break;
    default:
        break;
    }
}

} // namespace Starfish
