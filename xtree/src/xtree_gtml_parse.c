#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <errno.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <ctype.h>

#include "ds_str.h"
#include "ds_strbuilder.h"

#include "xtree_err.h"
#include "xtree.h"
#include "xtree_reader.h"
#include "xtree_scan.h"
#include "xtree_gtml_scan.h"

#include "xtree_gtml_parse.h"

#include "xtree_util.h"

#if 1
#define DIAG(msg,token)     do {\
  printf ("%8s: %s\n", \
          xtree_scan_token_text (token), msg); \
} while (0)
#endif


#define E(e,c,r,...)    do { \
  unsigned char *tmp = NULL; \
  ds_str_printf ((char **)&tmp, __VA_ARGS__); \
  ERROR (e, c, "%s:%zu:%zu: Error near\n---\n%s\n---\n%s", \
         xtree_reader_name (r), \
         xtree_reader_line (r), \
         xtree_reader_cpos (r), \
         xtree_reader_snippet (r, 64), \
         tmp); \
  free (tmp); \
} while (0);

#define U(s)      ((unsigned char *)s)
#define C(s)      ((char *)s)





/* *************************************************************************** *
 * Convenience/helper functions.
 */







/* *****************************************************************************
 * Parser functions
 *
 */


static void swallow_wspace (struct xtree_errobj_t *err, xtree_reader_t *reader)
{
  xtree_scan_token_t *ws = xtree_gtml_scan_wspace (err, reader);
  xtree_scan_token_free (&ws);
}

#if 1
// Types of tag endings
enum tag_term_t {
  tag_term_NONE = 0,
  tag_term_TAGONLY,
  tag_term_SCLOSING,
  tag_term_ERROR,
};

static enum tag_term_t tag_term (struct xtree_errobj_t *err,
                                 xtree_reader_t *reader)
{
  enum tag_term_t ret = tag_term_NONE;
  xtree_scan_token_t *tmp = NULL;
  int c = xtree_reader_peek (reader);
  if (c == '>') {
    tmp = xtree_gtml_scan_gt (err, reader);
    ret = (tmp && !(xtree_errchk (err))) ? tag_term_TAGONLY : tag_term_ERROR;
  }
  if (c == '/') {
    tmp = xtree_gtml_scan_sclosing (err, reader);
    ret = (tmp && !(xtree_errchk (err))) ? tag_term_SCLOSING : tag_term_ERROR;
  }
  xtree_scan_token_free (&tmp);
  return ret;
}
#endif

static xtree_node_t *toplevel_parse (struct xtree_errobj_t *err,
                                     xtree_node_t *parent,
                                     xtree_reader_t *reader,
                                     size_t depth,
                                     size_t max_depth);

#define INSIDE_TAG      (0)

static xtree_node_t *parse_tag (struct xtree_errobj_t *err,
                                xtree_node_t *parent,
                                xtree_reader_t *reader,
                                size_t depth,
                                size_t max_depth)
{
  /* Parsing tag is a bit complex, as we maintain state.
   * 1. Scan the name.
   * 2. loop attrs:
   *    2.1. Swallow whitespace.
   *    2.2. If _peek() == '>', { _get(); return }
   *    2.3. If _peek() == '/', { _scan_sclosing(); return }
   *    2.4. attr_name = _scan_attr_name()
   *    2.5. if _peek() == '=', { _scan_equal }
   *    2.6. if _peek() == '>' {_get(); return }
   *    2.7. if _peek() == '/' {_scan_closing(); return }
   *    2.8. attr_value = _scan_attr_value()
   *    2.9. node_set (name, value);
   * 3. parse_toplevel (...)
   */
  xtree_node_t *ret = NULL;
  xtree_scan_token_t *name = NULL;
  xtree_scan_token_t *attr_name = NULL;
  xtree_scan_token_t *attr_value = NULL;

  const unsigned char *attr_value_text = NULL;

  if (!(ret = xtree_node_new (err, parent, U (""), xtree_node_type_LIST))) {
    goto cleanup;
  }

  if (!(name = xtree_gtml_scan_tagname (err, reader)) ||
       (!(xtree_scan_token_text (name))[0])) {
    E (err, xtree_errcode_INVALID_TAGNAME, reader, "Empty tagnames not allowed");
    goto cleanup;
  }

  if (!(xtree_node_name_set (err, ret, xtree_scan_token_text (name)))) {
    goto cleanup;
  }

  xtree_node_flag_setbit (ret, INSIDE_TAG);

  enum tag_term_t close_type = tag_term_NONE;
  while (1) {
    xtree_scan_token_free (&attr_name);
    xtree_scan_token_free (&attr_value);
    swallow_wspace (err, reader);

    close_type = tag_term (err, reader);
    if (close_type == tag_term_ERROR) {
      E (err, xtree_errcode_UNTERMINATED_TAG, reader, "Error in tag termination");
      goto cleanup;
    }
    if (close_type != 0)
      break;

    if (!(attr_name = xtree_gtml_scan_attr_name (err, reader)) ||
        (!(xtree_scan_token_text (attr_name))[0])) {
      E (err, xtree_errcode_INVALID_ATTR_NAME, reader, "Empty attribute names not allowed");
      goto cleanup;
    }
    if ((xtree_reader_peek (reader)) != '=') {
      attr_value_text = U("");
    } else {
      xtree_reader_get (reader); // swallow the equals sign
      if (!(attr_value = xtree_gtml_scan_attr_value (err, reader))) {
        goto cleanup;
      }
      attr_value_text = xtree_scan_token_text (attr_value);
    }
    if (!(xtree_node_attr_new (err, ret,
                               xtree_scan_token_text (attr_name),
                               attr_value_text))) {
      goto cleanup;
    }
  }

  while ((close_type != tag_term_SCLOSING) &&
         (toplevel_parse (err, ret, reader, depth, max_depth))) {
    ;
  }

  if (close_type == tag_term_SCLOSING) {
    xtree_node_flag_clrbit (ret, INSIDE_TAG);
  }

cleanup:
  xtree_scan_token_free (&name);
  xtree_scan_token_free (&attr_name);
  xtree_scan_token_free (&attr_value);
  if (xtree_errchk (err)) {
    xtree_node_free (&ret);
  }
  return ret;
}

typedef xtree_scan_token_t *(scan_atom_func_t) (struct xtree_errobj_t *, xtree_reader_t *);

static xtree_node_t *parse_atom (struct xtree_errobj_t *err,
                                 xtree_node_t *parent,
                                 xtree_reader_t *reader,
                                 char *name,
                                 scan_atom_func_t *fptr)
{
  xtree_node_t *ret = NULL;
  xtree_scan_token_t *token = NULL;

  if (!(token = fptr (err, reader))) {
    goto cleanup;
  }
  if (!(ret = xtree_node_new (err, parent,
                              xtree_util_strlower (U(name)),
                              xtree_node_type_ATOM))) {
    goto cleanup;
  }
  if (!(xtree_node_value_set (err, ret, xtree_scan_token_text (token)))) {
    goto cleanup;
  }

cleanup:
  xtree_scan_token_free (&token);
  if (xtree_errchk (err)) {
    xtree_node_free (&ret);
  }
  return ret;
}


static xtree_node_t *parse_ecode (struct xtree_errobj_t *err,
                                  xtree_node_t *parent,
                                  xtree_reader_t *reader)
{
  return parse_atom (err, parent, reader, "#entity", xtree_gtml_scan_ecode);
}

static xtree_node_t *parse_comment (struct xtree_errobj_t *err,
                                    xtree_node_t *parent,
                                    xtree_reader_t *reader)
{
  return parse_atom (err, parent, reader, "#comment", xtree_gtml_scan_comment);
}

static xtree_node_t *parse_cdata (struct xtree_errobj_t *err,
                                  xtree_node_t *parent,
                                  xtree_reader_t *reader)
{
  return parse_atom (err, parent, reader, "#cdata", xtree_gtml_scan_cdata);
}

static xtree_node_t *parse_directive (struct xtree_errobj_t *err,
                                      xtree_node_t *parent,
                                      xtree_reader_t *reader)
{
  return parse_atom (err, parent, reader, "#directive", xtree_gtml_scan_directive);
}

static xtree_node_t *parse_content (struct xtree_errobj_t *err,
                                    xtree_node_t *parent,
                                    xtree_reader_t *reader)
{
  return parse_atom (err, parent, reader, "#text", xtree_gtml_scan_content);
}


enum token_type_t {
  token_type_DEFAULT = 0,
  token_type_LT,
  token_type_AMP,
  token_type_WSPACE,
  token_type_CLOSING,
  token_type_NONE,
  token_type_COMMENT,
  token_type_DIRECTIVE,
  token_type_CDATA,
  token_type_ERROR,
};

static enum token_type_t token_type (const unsigned char *buf)
{
  if (buf[0] == '<') {

    if (buf[1] == '/')
      return token_type_CLOSING;

    if (buf[1] == '!') {

      if (buf[2] == '-' && buf[3] == '-')
        return token_type_COMMENT;

      if ((memcmp (&buf[2], "[CDATA[", strlen ("CDATA["))) == 0)
        return token_type_CDATA;

      return token_type_ERROR;
    }

    if (buf[1] == '?')
      return token_type_DIRECTIVE;

    return token_type_LT;
  }

  if (buf[0] == '&')
    return token_type_AMP;

  if (isspace (buf[0]))
    return token_type_WSPACE;

  if (!buf[0])
    return token_type_NONE;

  return token_type_DEFAULT;
}

static xtree_node_t *toplevel_parse (struct xtree_errobj_t *err,
                                     xtree_node_t *parent,
                                     xtree_reader_t *reader,
                                     size_t depth,
                                     size_t max_depth)
{
  xtree_node_t *child = NULL;
  xtree_scan_token_t *tmp = NULL;
  unsigned char labuf[10];

  if (depth >= max_depth) {
    E (err, xtree_errcode_DEPTH_EXCEEDED, reader,
       "Depth %zu exceeds max permissable depth %zu",
       depth, max_depth);
    goto cleanup;
  }

  memset (labuf, 0, sizeof labuf);
  xtree_reader_lookahead (reader, labuf, sizeof labuf);
  // printf ("Checking [%s]\n", labuf);
  switch (token_type (labuf)) {
    case token_type_LT:        // <
      child = parse_tag (err, parent, reader, depth + 1, max_depth);
      break;

    case token_type_CLOSING:  // </
      if (!(tmp = xtree_gtml_scan_close_tag (err, reader))) {
        E (err, xtree_errcode_UNTERMINATED_TAG, reader, "Expected a closign tagname");
        goto cleanup;
      }
      const unsigned char *otag = (xtree_node_name_get (parent));
      const unsigned char *ctag = (xtree_scan_token_text (tmp));
      if ((strcmp (C(otag), C(ctag))) != 0) {
        E (err, xtree_errcode_MISMATCHED_TAG, reader,
           "Closing tag [%s] does not match opening tag [%s]",
           ctag, otag);
        goto cleanup;
      }
      xtree_node_flag_clrbit (parent, INSIDE_TAG);
      child = NULL;
      goto cleanup;

    case token_type_AMP:       // &...;
      child = parse_ecode (err, parent, reader);
      break;

    case token_type_COMMENT:   // <!--...-->
      child = parse_comment (err, parent, reader);
      break;

    case token_type_CDATA:   // <![CDATA[...]]
      child = parse_cdata (err, parent, reader);
      break;

    case token_type_DIRECTIVE:   // <?...?>
      child = parse_directive (err, parent, reader);
      break;

    case token_type_NONE:      // EOF?
      child = NULL;
      break;

    case token_type_ERROR:
      E (err, xtree_errcode_UNEXPECTED_TOKEN, reader, "Unexpected token found");
      child = NULL;
      break;

    case token_type_WSPACE:    // Any whitespace
    default:          // Everything else
      child = parse_content (err, parent, reader);
      break;
  }

cleanup:
  xtree_scan_token_free (&tmp);
  if (xtree_errchk (err)) {
    xtree_node_free (&child);
  }
  return child;
}
















xtree_node_t *xtree_gtml_parse (struct xtree_errobj_t *err,
                                xtree_node_t *parent,
                                xtree_reader_t *reader,
                                size_t max_depth)
{
  /* **************************************************************************
   * This toplevel function cannot be recursive; need a recursive function to
   * actually do the recursion, with a depth of zero
   *
   */

  xtree_errobj_reset (err, 1024);
  bool free_parent = false;
  if (!parent) {
    if (!(parent = xtree_node_new (err, NULL,
                                   (unsigned char *)"ac",
                                   xtree_node_type_LIST))) {
      return NULL;
    }
    free_parent = true;
  }
  xtree_node_t *ret = NULL;

  while ((ret = toplevel_parse (err, parent, reader, 0, max_depth))) {
    if (xtree_node_flag_getbit (ret, INSIDE_TAG)) {
      E (err, xtree_errcode_UNCLOSED_ELEMENT, reader, "Unclosed tag parsed");
      break;
    }
  }
  if (!ret && free_parent) {
    xtree_node_free (&parent);
  }
  return parent;
}



static bool gtml_dump (struct xtree_errobj_t *err, const xtree_node_t *node,
                       ds_strbuilder_t *sb, size_t indent, size_t level);

#if 0
static bool dump_indent (struct xtree_errobj_t *err,
                         ds_strbuilder_t *sb,
                         size_t indent, size_t level)
{
  for (size_t i=0; i < (level * indent); i++) {
    if (!(ds_strbuilder_append (sb, (const unsigned char *)" ", NULL))) {
      ERROR (err, xtree_errcode_OOM, "OOM dumping indentation");
      return false;
    }
  }
  return true;
}

static bool dump_atom (struct xtree_errobj_t *err, const xtree_node_t *node,
                       ds_strbuilder_t *sb, size_t indent, size_t level)
{
  bool ret = true;
  (void)indent;
  (void)level;
  ret = ret && ds_strbuilder_append (sb, (const unsigned char *)" ", NULL);
  ret = ret && ds_strbuilder_append (sb,
                                     xtree_node_value_get (err, node),
                                     NULL);
  return ret;
}

static bool dump_string (struct xtree_errobj_t *err, const xtree_node_t *node,
                         ds_strbuilder_t *sb, size_t indent, size_t level)
{
  bool ret = true;
  (void)indent;
  (void)level;
  ret = ret && ds_strbuilder_append (sb, (const unsigned char *)" ", NULL);
  ret = ret && ds_strbuilder_append (sb,
                                     (const unsigned char *)"\"",
                                     xtree_node_value_get (err, node),
                                     (const unsigned char *)"\"",
                                     NULL);
  return ret;
}
#endif


enum name_type_t {
  name_type_VALUE = 0,
  name_type_ENTITY,
  name_type_COMMENT,
  name_type_CDATA,
  name_type_DIRECTIVE,
};

static enum name_type_t name_type (const unsigned char *name)
{
  static const struct {
    enum name_type_t type;
    const unsigned char *name;
  } names[] = {
    { name_type_VALUE,        U("#XXX")          },
    { name_type_ENTITY,       U("#entity")      },
    { name_type_COMMENT,      U("#comment")     },
    { name_type_CDATA,        U("#cdata")       },
    { name_type_DIRECTIVE,    U("#directive")   },
  };

  for (size_t i=0; i < (sizeof names / sizeof names[0]); i++) {
    if ((strcmp (C(name), C(names[i].name))) == 0) {
      return names[i].type;
    }
  }

  return name_type_VALUE;
}

static unsigned char *esc_quotes (const unsigned char *value)
{
  unsigned char *ret = NULL;
  size_t value_len = strlen (C(value)) * 2;

  if (!(ret = calloc (value_len + 1, 1)))
    return NULL;

  size_t idx = 0;
  for (size_t i=0; value && value[i]; i++) {
    if (value[i] == '"' || value[i] == '\'' || value[i] == '\\')
      ret[idx++] = '\\';
    ret[idx++] = value[i];
  }
  return ret;
}

static bool gtml_dump (struct xtree_errobj_t *err, const xtree_node_t *node,
                       ds_strbuilder_t *sb, size_t indent, size_t level)
{
#define SPRINT(...)     do {\
  if (!(ds_str_printf ((char **)&tmp, __VA_ARGS__))) {\
    ERROR (err, xtree_errcode_OOM, "OOM printing string");\
    goto cleanup;\
  }\
} while (0)

#define APPEND(...)   do {\
  if (!(ds_strbuilder_append (sb, (unsigned char *)__VA_ARGS__))) {\
    ERROR (err, xtree_errcode_OOM, "OOM appending to string");\
    goto cleanup;\
  }\
} while (0)

#define INDENT     \
  for (size_t i=0; i < level; i++) {\
    for (size_t j=0; j < indent; j++) {\
      APPEND ((unsigned char *)" ", NULL);\
    }\
  }\

  unsigned char *tmp = NULL;
  const unsigned char *lt = U("<");
  const unsigned char *gt = U(">");
  const unsigned char *name = xtree_node_name_get (node);
  enum xtree_node_type_t type = xtree_node_type_get (node);
  size_t nattrs = xtree_node_attr_count (node);
  unsigned char *value = NULL;

  INDENT;

  if (name[0] != '#') {
    APPEND (lt, xtree_node_name_get (node), NULL);
    for (size_t i=0; i < nattrs; i++) {
      const unsigned char *attr_name = xtree_node_attr_name_get (node, i);
      const unsigned char *attr_value = xtree_node_attr_value_get (node, i);
      free (value);
      if (!(value = esc_quotes (attr_value))) {
        ERROR (err, xtree_errcode_OOM,
           "Failed to escape value of %zu bytes", strlen (C(attr_value)));
        goto cleanup;
      }
      APPEND (U(" "), attr_name, "='", value, "'", NULL);
    }
    APPEND (gt, NULL);
  }

  if (name[0] == '#') {
    switch (name_type (name)) {
      case name_type_ENTITY:
        APPEND ("&", xtree_node_value_get (err, node), ";", NULL);
        break;

      case name_type_COMMENT:
        APPEND ("<!--", xtree_node_value_get (err, node), "-->", NULL);
        break;

      case name_type_CDATA:
        APPEND ("<![CDATA[", xtree_node_value_get (err, node), "]]>", NULL);
        break;

      case name_type_DIRECTIVE:
        APPEND ("<?", xtree_node_value_get (err, node), "?>", NULL);
        break;

      case name_type_VALUE:
        if (type == xtree_node_type_ATOM) {
          APPEND (xtree_node_value_get (err, node), NULL);
        }
        break;
    }
  }

  if (type == xtree_node_type_LIST) {
    size_t nchildren = xtree_node_child_count (node);
    xtree_node_t *child = NULL;
    for (size_t i=0; i<nchildren; i++) {
      if (!(child = xtree_node_child_get (err, node, i)))
        goto cleanup;

      if (!(gtml_dump (err, child, sb, indent, level + 1)))
        goto cleanup;
    }
    if (name[0] != '#') {
      APPEND (lt, "/", xtree_node_name_get (node), gt, NULL);
    }
  }

cleanup:
  free (tmp);
  free (value);
  return xtree_errchk (err) == true ? false : true;
}

char *xtree_gtml_parse_dump (struct xtree_errobj_t *err,
                             const xtree_node_t *gtml_node,
                             size_t indent)
{
  ds_strbuilder_t *sb = ds_strbuilder_new (NULL);
  if (!(gtml_dump (err, gtml_node, sb, indent, 0))) {
    ds_strbuilder_del (sb);
    return NULL;
  }
  char *ret = ds_strbuilder_build (sb);
  ds_strbuilder_del (sb);
  return ret;
}


