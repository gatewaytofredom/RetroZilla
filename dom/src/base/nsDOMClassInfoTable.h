/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1/GPL 2.0/LGPL 2.1
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * The Original Code is RetroZilla.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */





#ifndef nsDOMClassInfoTable_h___
#define nsDOMClassInfoTable_h___

#include "nsDOMClassInfo.h"

/* RetroZilla (card 192): single X-macro source of truth for the DOM
   class-info table.  Every entry of the former positional sClassInfoData[]
   array in nsDOMClassInfo.cpp lives here exactly once (conditional entries
   keep their original MOZ_XUL / MOZ_SVG / MOZ_ENABLE_CANVAS guards);
   nsDOMClassInfo.cpp expands RZ_DOM_CLASSINFO_TABLE inside the array
   initializer, so the table and the eDOMClassInfo_* enum can never drift
   apart unnoticed (the debug mDebugID check plus
   scripts/check_vc6_compat.py enforce the sync).  Consumers must define
   RZ_DOM_CI_ENTRY / RZ_DOM_CI_ENTRY_NAME before expanding
   RZ_DOM_CLASSINFO_TABLE. */

#define RZ_DOM_CLASSINFO_TABLE_PART0 \
  RZ_DOM_CI_ENTRY(Window, nsWindowSH, DEFAULT_SCRIPTABLE_FLAGS | WINDOW_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Location, nsLocationSH, (DOM_DEFAULT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_PRECREATE) & ~nsIXPCScriptable::ALLOW_PROP_MODS_TO_PROTOTYPE) \
  RZ_DOM_CI_ENTRY(Navigator, nsNavigatorSH, DOM_DEFAULT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_PRECREATE) \
  RZ_DOM_CI_ENTRY(Plugin, nsPluginSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(PluginArray, nsPluginArraySH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(MimeType, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(MimeTypeArray, nsMimeTypeArraySH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(BarProp, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(History, nsHistorySH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Screen, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XMLDocument, nsDocumentSH, DOCUMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_ENUMERATE) \
  RZ_DOM_CI_ENTRY(DocumentType, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(DOMImplementation, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(DOMException, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(DocumentFragment, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Element, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Attr, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Text, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Comment, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CDATASection, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(ProcessingInstruction, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Entity, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(EntityReference, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Notation, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(NodeList, nsArraySH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(NamedNodeMap, nsNamedNodeMapSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(DocumentStyleSheetList, StyleSheetList, nsStyleSheetListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(RZClientRect, ClientRect, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(RZTokenList, TokenList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Event, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(MutationEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(UIEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(MouseEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(KeyboardEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(PopupBlockedEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLDocument, nsHTMLDocumentSH, DOCUMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_ENUMERATE) \
  RZ_DOM_CI_ENTRY(HTMLCollection, nsHTMLCollectionSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLOptionsCollection, nsHTMLOptionsCollectionSH, ARRAY_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_SETPROPERTY) \
  RZ_DOM_CI_ENTRY_NAME(HTMLFormControlCollection, HTMLCollection, nsFormControlListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(HTMLGenericCollection, HTMLCollection, nsHTMLCollectionSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLAnchorElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLAppletElement, nsHTMLAppletElementSH, EXTERNAL_OBJ_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLAreaElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLBRElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLBaseElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLBaseFontElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLBodyElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLButtonElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLDListElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLDelElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLDirectoryElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLDivElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLEmbedElement, nsHTMLPluginObjElementSH, EXTERNAL_OBJ_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLFieldSetElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLFontElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLFormElement, nsHTMLFormElementSH, ELEMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_GETPROPERTY | nsIXPCScriptable::WANT_NEWENUMERATE) \
  RZ_DOM_CI_ENTRY(HTMLFrameElement, nsHTMLFrameElementSH, FRAME_ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLFrameSetElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLHRElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLHeadElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLHeadingElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLHtmlElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLIFrameElement, nsHTMLFrameElementSH, FRAME_ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLImageElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLInputElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLInsElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLIsIndexElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLLIElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLLabelElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLLegendElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLLinkElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLMapElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLMenuElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLMetaElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLModElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLOListElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLObjectElement, nsHTMLPluginObjElementSH, EXTERNAL_OBJ_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLOptGroupElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLOptionElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLParagraphElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLParamElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLPreElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLQuoteElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLScriptElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLSelectElement, nsHTMLSelectElementSH, ELEMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_GETPROPERTY) \
  RZ_DOM_CI_ENTRY(HTMLSpacerElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLSpanElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLStyleElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableCaptionElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableCellElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableColElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableColGroupElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableRowElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTableSectionElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTextAreaElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLTitleElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLUListElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLUnknownElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(HTMLWBRElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSStyleRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSCharsetRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSImportRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSMediaRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSKeyframesRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSKeyframeRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSNameSpaceRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSRuleList, nsCSSRuleListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSGroupRuleRuleList, nsCSSRuleListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(MediaList, nsMediaListSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(StyleSheetList, nsDOMGenericSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSStyleSheet, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSStyleDeclaration, nsCSSStyleDeclSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(ComputedCSSStyleDeclaration, nsCSSStyleDeclSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(ROCSSPrimitiveValue, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Range, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Selection, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF0 RZ_DOM_CLASSINFO_TABLE_PART0

#ifdef MOZ_XUL
#define RZ_DOM_CLASSINFO_TABLE_PART1 \
  RZ_DOM_CI_ENTRY(XULDocument, nsDocumentSH, DOCUMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_ENUMERATE) \
  RZ_DOM_CI_ENTRY(XULElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XULCommandDispatcher, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(XULNodeList, NodeList, nsArraySH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(XULNamedNodeMap, NamedNodeMap, nsNamedNodeMapSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(XULAttr, Attr, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_XUL */

#ifdef MOZ_XUL
#define RZ_DOM_CI_TABLE_REF1 RZ_DOM_CLASSINFO_TABLE_PART1
#else
#define RZ_DOM_CI_TABLE_REF1
#endif /* ifdef MOZ_XUL */

#define RZ_DOM_CLASSINFO_TABLE_PART2 \
  RZ_DOM_CI_ENTRY(XULControllers, nsNonDOMObjectSH, DEFAULT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF2 RZ_DOM_CLASSINFO_TABLE_PART2

#ifdef MOZ_XUL
#define RZ_DOM_CLASSINFO_TABLE_PART3 \
  RZ_DOM_CI_ENTRY(BoxObject, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(TreeSelection, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(TreeContentView, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_XUL */

#ifdef MOZ_XUL
#define RZ_DOM_CI_TABLE_REF3 RZ_DOM_CLASSINFO_TABLE_PART3
#else
#define RZ_DOM_CI_TABLE_REF3
#endif /* ifdef MOZ_XUL */

#define RZ_DOM_CLASSINFO_TABLE_PART4 \
  RZ_DOM_CI_ENTRY(Crypto, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CRMFObject, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(TreeWalker, nsDOMGCParticipantSH, GCPARTICIPANT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSRect, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(ChromeWindow, nsWindowSH, DEFAULT_SCRIPTABLE_FLAGS | WINDOW_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSRGBColor, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(RangeException, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CSSValueList, nsCSSValueListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY_NAME(ContentList, HTMLCollection, nsContentListSH, ARRAY_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_PRECREATE) \
  RZ_DOM_CI_ENTRY(XMLStylesheetProcessingInstruction, nsNodeSH, NODE_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(ImageDocument, nsHTMLDocumentSH, DOCUMENT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_ENUMERATE)

#define RZ_DOM_CI_TABLE_REF4 RZ_DOM_CLASSINFO_TABLE_PART4

#ifdef MOZ_XUL
#define RZ_DOM_CLASSINFO_TABLE_PART5 \
  RZ_DOM_CI_ENTRY(XULTemplateBuilder, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XULTreeBuilder, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_XUL */

#ifdef MOZ_XUL
#define RZ_DOM_CI_TABLE_REF5 RZ_DOM_CLASSINFO_TABLE_PART5
#else
#define RZ_DOM_CI_TABLE_REF5
#endif /* ifdef MOZ_XUL */

#define RZ_DOM_CLASSINFO_TABLE_PART6 \
  RZ_DOM_CI_ENTRY(DOMStringList, nsStringListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(NameList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF6 RZ_DOM_CLASSINFO_TABLE_PART6

#ifdef MOZ_XUL
#define RZ_DOM_CLASSINFO_TABLE_PART7 \
  RZ_DOM_CI_ENTRY(TreeColumn, nsDOMGenericSH, DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(TreeColumns, nsTreeColumnsSH, ARRAY_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_XUL */

#ifdef MOZ_XUL
#define RZ_DOM_CI_TABLE_REF7 RZ_DOM_CLASSINFO_TABLE_PART7
#else
#define RZ_DOM_CI_TABLE_REF7
#endif /* ifdef MOZ_XUL */

#define RZ_DOM_CLASSINFO_TABLE_PART8 \
  RZ_DOM_CI_ENTRY(CSSMozDocumentRule, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(BeforeUnloadEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF8 RZ_DOM_CLASSINFO_TABLE_PART8

#ifdef MOZ_SVG
#define RZ_DOM_CLASSINFO_TABLE_PART9 \
  RZ_DOM_CI_ENTRY(SVGDocument, nsDocumentSH, DOCUMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGCircleElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGClipPathElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGDefsElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGDescElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGEllipseElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGGElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGGradientElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGImageElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGLinearGradientElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGLineElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGMarkerElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGMetadataElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPolygonElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPolylineElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGRadialGradientElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGRectElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGScriptElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGStopElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGStyleElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGSVGElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGSymbolElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGTextElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGTitleElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGTSpanElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGUseElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAngle, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedAngle, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedEnumeration, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedLength, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedLengthList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedNumber, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedNumberList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedPoints, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedPreserveAspectRatio, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedRect, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedString, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGAnimatedTransformList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGException, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGLength, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGLengthList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGMatrix, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGNumber, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGNumberList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegArcAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegArcRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegClosePath, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoCubicAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoCubicRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoCubicSmoothAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoCubicSmoothRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoQuadraticAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoQuadraticRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoQuadraticSmoothAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegCurvetoQuadraticSmoothRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoHorizontalAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoHorizontalRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoVerticalAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegLinetoVerticalRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegMovetoAbs, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPathSegMovetoRel, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPoint, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPointList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGPreserveAspectRatio, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGRect, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGTransform, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGTransformList, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(SVGZoomEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_SVG */

#ifdef MOZ_SVG
#define RZ_DOM_CI_TABLE_REF9 RZ_DOM_CLASSINFO_TABLE_PART9
#else
#define RZ_DOM_CI_TABLE_REF9
#endif /* ifdef MOZ_SVG */

#define RZ_DOM_CLASSINFO_TABLE_PART10 \
  RZ_DOM_CI_ENTRY(HTMLCanvasElement, nsHTMLElementSH, ELEMENT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF10 RZ_DOM_CLASSINFO_TABLE_PART10

#ifdef MOZ_ENABLE_CANVAS
#define RZ_DOM_CLASSINFO_TABLE_PART11 \
  RZ_DOM_CI_ENTRY(CanvasRenderingContext2D, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CanvasGradient, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Path2D, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(CanvasPattern, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)
#endif /* ifdef MOZ_ENABLE_CANVAS */

#ifdef MOZ_ENABLE_CANVAS
#define RZ_DOM_CI_TABLE_REF11 RZ_DOM_CLASSINFO_TABLE_PART11
#else
#define RZ_DOM_CI_TABLE_REF11
#endif /* ifdef MOZ_ENABLE_CANVAS */

#define RZ_DOM_CLASSINFO_TABLE_PART12 \
  RZ_DOM_CI_ENTRY(SmartCardEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(PageTransitionEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Storage, nsStorageSH, DOM_DEFAULT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_NEWRESOLVE | nsIXPCScriptable::WANT_GETPROPERTY | nsIXPCScriptable::WANT_SETPROPERTY | nsIXPCScriptable::WANT_DELPROPERTY | nsIXPCScriptable::DONT_ENUM_STATIC_PROPS | nsIXPCScriptable::WANT_NEWENUMERATE) \
  RZ_DOM_CI_ENTRY(StorageList, nsStorageListSH, ARRAY_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(StorageItem, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(StorageEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(Constructor, nsDOMConstructorSH, (DEFAULT_SCRIPTABLE_FLAGS | nsIXPCScriptable::WANT_CONSTRUCT | nsIXPCScriptable::WANT_HASINSTANCE) & ~(nsIXPCScriptable::WANT_PRECREATE | nsIXPCScriptable::WANT_POSTCREATE | nsIXPCScriptable::WANT_CHECKACCESS | nsIXPCScriptable::WANT_NEWRESOLVE))

#define RZ_DOM_CI_TABLE_REF12 RZ_DOM_CLASSINFO_TABLE_PART12

#if defined(MOZ_SVG)
#define RZ_DOM_CLASSINFO_TABLE_PART13 \
  RZ_DOM_CI_ENTRY(SVGTextPathElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS)
#endif /* if defined(MOZ_SVG) */

#if defined(MOZ_SVG)
#define RZ_DOM_CI_TABLE_REF13 RZ_DOM_CLASSINFO_TABLE_PART13
#else
#define RZ_DOM_CI_TABLE_REF13
#endif /* if defined(MOZ_SVG) */

#define RZ_DOM_CLASSINFO_TABLE_PART14 \
  RZ_DOM_CI_ENTRY(WindowRoot, nsEventReceiverSH, nsIXPCScriptable::WANT_MARK) \
  RZ_DOM_CI_ENTRY(DOMParser, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XMLSerializer, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XMLHttpProgressEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS) \
  RZ_DOM_CI_ENTRY(XMLHttpRequest, nsDOMGCParticipantSH, GCPARTICIPANT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF14 RZ_DOM_CLASSINFO_TABLE_PART14

#if defined(MOZ_SVG) && defined(MOZ_SVG_FOREIGNOBJECT)
#define RZ_DOM_CLASSINFO_TABLE_PART15 \
  RZ_DOM_CI_ENTRY(SVGForeignObjectElement, nsElementSH, ELEMENT_SCRIPTABLE_FLAGS)
#endif /* if defined(MOZ_SVG) && defined(MOZ_SVG_FOREIGNOBJECT) */

#if defined(MOZ_SVG) && defined(MOZ_SVG_FOREIGNOBJECT)
#define RZ_DOM_CI_TABLE_REF15 RZ_DOM_CLASSINFO_TABLE_PART15
#else
#define RZ_DOM_CI_TABLE_REF15
#endif /* if defined(MOZ_SVG) && defined(MOZ_SVG_FOREIGNOBJECT) */

#define RZ_DOM_CLASSINFO_TABLE_PART16 \
  RZ_DOM_CI_ENTRY(XULCommandEvent, nsDOMGenericSH, DOM_DEFAULT_SCRIPTABLE_FLAGS)

#define RZ_DOM_CI_TABLE_REF16 RZ_DOM_CLASSINFO_TABLE_PART16

#define RZ_DOM_CLASSINFO_TABLE \
  RZ_DOM_CI_TABLE_REF0 \
  RZ_DOM_CI_TABLE_REF1 \
  RZ_DOM_CI_TABLE_REF2 \
  RZ_DOM_CI_TABLE_REF3 \
  RZ_DOM_CI_TABLE_REF4 \
  RZ_DOM_CI_TABLE_REF5 \
  RZ_DOM_CI_TABLE_REF6 \
  RZ_DOM_CI_TABLE_REF7 \
  RZ_DOM_CI_TABLE_REF8 \
  RZ_DOM_CI_TABLE_REF9 \
  RZ_DOM_CI_TABLE_REF10 \
  RZ_DOM_CI_TABLE_REF11 \
  RZ_DOM_CI_TABLE_REF12 \
  RZ_DOM_CI_TABLE_REF13 \
  RZ_DOM_CI_TABLE_REF14 \
  RZ_DOM_CI_TABLE_REF15 \
  RZ_DOM_CI_TABLE_REF16


/* ------------------------------------------------------------------ */
/* RetroZilla (card 192): internals shared between nsDOMClassInfo.cpp  */
/* and the extracted nsWindowSH.cpp.  The symbols below used to be      */
/* file-static in nsDOMClassInfo.cpp; they are now extern so the       */
/* nsWindowSH implementation in nsWindowSH.cpp can use them too.       */
/* ------------------------------------------------------------------ */

#include "nsIXPConnect.h"
#include "nsIWeakReference.h"
#include "nsIDOMConstructor.h"
#include "nsPIDOMWindow.h"

class nsIXPConnectWrappedNative;

extern nsDOMClassInfoData sClassInfoData[];

struct nsContractIDMapData
{
  PRInt32 mDOMClassInfoID;
  const char *mContractID;
};
extern const nsContractIDMapData kConstructorMap[];
extern const PRUint32 kConstructorMapCount;
extern const nsCID kDOMSOF_CID;
JSObject* GetGlobalJSObject(JSContext *cx, JSObject *obj);
const char* CutPrefix(const char *aName);

extern const nsIXPConnectWrappedNative *cached_win_wrapper;
extern const JSContext *cached_win_cx;
extern PRBool cached_win_needs_check;
PRBool needsSecurityCheck(JSContext *cx, nsIXPConnectWrappedNative *wrapper);
void PrintWarningOnConsole(JSContext *cx, const char *aWarning);

#include "pldhash.h"
extern PLDHashTable sPreservedWrapperTable;
extern PLDHashTable sExternallyReferencedTable;
extern PLDHashTable sRootWhenExternallyReferencedTable;

/* The window-global DOM constructor helper, shared by nsWindowSH.cpp
   (GlobalResolve/NewResolve) and nsDOMClassInfo.cpp (nsDOMConstructorSH). */
class nsDOMConstructor : public nsIDOMConstructor
{
protected:
  nsDOMConstructor(const PRUnichar *aName,
                   nsPIDOMWindow* aOwner)
    : mClassName(aName),
      mWeakOwner(do_GetWeakReference(aOwner))

  {
  }

public:

  static nsresult Create(const PRUnichar* aName,
                         nsPIDOMWindow* aOwner,
                         nsDOMConstructor** aResult);

  virtual ~nsDOMConstructor();

  NS_DECL_ISUPPORTS
  NS_DECL_NSIDOMCONSTRUCTOR

  nsresult Construct(nsIXPConnectWrappedNative *wrapper, JSContext *cx,
                     JSObject *obj, PRUint32 argc, jsval *argv,
                     jsval *vp, PRBool *_retval);

  nsresult HasInstance(nsIXPConnectWrappedNative *wrapper, JSContext *cx,
                       JSObject *obj, jsval val, PRBool *bp,
                       PRBool *_retval);

  nsresult Install(JSContext *cx, JSObject *target, jsval thisAsVal)
  {
    PRBool doSecurityCheckInAddProperty =
      nsDOMClassInfo::sDoSecurityCheckInAddProperty;
    nsDOMClassInfo::sDoSecurityCheckInAddProperty = PR_FALSE;

    JSBool ok =
      ::JS_DefineUCProperty(cx, target,
                            NS_REINTERPRET_CAST(const jschar *, mClassName),
                            nsCRT::strlen(mClassName), thisAsVal, nsnull,
                            nsnull, 0);

    nsDOMClassInfo::sDoSecurityCheckInAddProperty =
      doSecurityCheckInAddProperty;
    return ok ? NS_OK : NS_ERROR_UNEXPECTED;
  }

private:
  const PRUnichar *mClassName;
  nsWeakPtr        mWeakOwner;
};

#endif /* nsDOMClassInfoTable_h___ */
