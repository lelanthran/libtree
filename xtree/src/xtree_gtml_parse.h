
#ifndef H_XTREE_GTML_PARSE
#define H_XTREE_GTML_PARSE

/* *****************************************************************************
# GTML Language Specification

*Language specification. Processing semantics are out of scope.*

## 1. Encoding

Input is a byte stream. All content is stored verbatim; no normalization,
decoding, or validation is performed.

## 2. Elements

`<name attrs>` opens, `<name attrs/>` self-closes, `</name>` closes. Open and
self-closing tags may contain attributes. Close tags contain only a name.
Elements must be explicitly closed or self-closed.

## 3. Names

Tag names and attribute names may contain any byte except their boundary
characters.

- **Tag name boundaries**: whitespace, `>`, `/`, `#`
- **Attribute name boundaries**: whitespace, `>`, `/`, `#`, `=`

Names are lower-cased (ASCII `A`–`Z` only; all other bytes are unchanged).

## 4. Attributes

`name=value` or `name` (implies empty value). No whitespace around `=`. Values
may be double-quoted (`"..."`), single-quoted (`'...'`), or unquoted. Unquoted
values end at whitespace, `>`, or `/`.

## 5. Quoted Value Escapes

In quoted values, `\` followed by any byte produces that byte; the backslash is
dropped. No exceptions, no special sequences. `\` at end of input is an error.

## 6. Content

Text between tags is stored verbatim. Content scanning stops at `<` or `&`.

## 7. Special Nodes

| Node      | Syntax              | Terminator  |
|-----------|---------------------|-------------|
| Entity    | `&...;`             | first `;`   |
| Comment   | `<!-- ... -->`      | first `-->` |
| CDATA     | `<![CDATA[ ... ]]>` | first `]]>` |
| Directive | `<? ... ?>`         | first `?>`  |

Content between delimiters is stored verbatim. Entities are not decoded. Numeric
entity content (`&#123;`, `&#xE9;`) is lower-cased.

## 8. Tree Structure

Root is a list. Elements are list nodes with attributes and children. Text,
entities, comments, CDATA, and directives are leaf nodes. Multiple top-level
nodes are permitted (forest). Maximum nesting depth is configurable; exceeding
it is an error.

## 9. Not Supported

DOCTYPE, void elements, raw-text elements, implied close tags, attributes in
close tags, whitespace around `=`, whitespace between `/` and `>`, leading
whitespace in close tags.

## 10. Errors

This spec defines what is accepted and what is rejected. Error codes are
implementation-defined.

---

## Examples

*Tree notation: elements show `[attr=val]`; leaf nodes are `#text`, `#entity`,
`#comment`, `#cdata`, `#directive`. Children are indented.*

**Element with attributes and text content:**

```gttml
<p class="intro">Hello world</p>
```
```
p [class=intro]
  #text "Hello world"
```

**Self-closing and nested elements:**

```gttml
<div id="main"><br/><span>text</span></div>
```
```
div [id=main]
  br
  span
    #text "text"
```

**Mixed content with entity (not decoded):**

```gttml
<a>x &amp; y</a>
```
```
a
  #text "x "
  #entity "amp"
  #text " y"
```

**Comment, CDATA, and directive — all verbatim:**

```gttml
<?xml version="1.0"?><!-- note --><a><![CDATA[<b>]]></a>
```
```
#directive "xml version=\"1.0\""
#comment " note "
a
  #cdata "<b>"
```

**Backslash escape (any byte after `\` is literal):**

```gttml
<a x="a\"b\"c"/>
```
```
a [x=a"b"c]
```

**Unquoted and empty-value attributes:**

```gttml
<a x=1 y z='3'/>
```
```
a [x=1, y=, z=3]
```

**Verbatim content (no normalization of whitespace):**

```gttml
<a>line1
line2</a>
```
```
a
  #text "line1\nline2"
```

**Forest (multiple root nodes):**

```gttml
<a/><b></b>
```
```
a
b
```

**Names lower-cased, values not:**

```gttml
<A X="Value"/>
```
```
a [x=Value]
```

### Rejected

```
<br>              void element — must be <br/> or <br></br>
<a></b>           mismatched close tag
<a x = "1">       whitespace around =
<a></ a>          leading whitespace in close tag
<a></a x>         attributes in close tag
<a / >            whitespace between / and >
<!DOCTYPE html>   DOCTYPE not supported
<a><b></a></b>    crossed nesting (not auto-closed)
```
 * ****************************************************************************/

#ifdef __cplusplus
extern "C" {
#endif

  xtree_node_t *xtree_gtml_parse (struct xtree_errobj_t *err,
                                  xtree_node_t *parent,
                                  xtree_reader_t *reader,
                                  size_t max_depth);

  // Convert a GTML that was parsed into an xtree_node_t back into a GTML
  // string. The caller is responsible for freeing the returned value.
  char *xtree_gtml_parse_dump (struct xtree_errobj_t *err,
                               const xtree_node_t *tml_node,
                               size_t indent);


#ifdef __cplusplus
};
#endif


#endif


