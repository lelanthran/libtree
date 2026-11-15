#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>


#include <unistd.h>


#include "ds_str.h"
#include "ds_strbuilder.h"


#include "xtree_err.h"
#include "xtree.h"
#include "xtree_reader.h"
#include "xtree_scan.h"

#include "xtree_gtml_scan.h"
#include "xtree_gtml_parse.h"


/* All xtree text (names, values, attribute keys, input) is unsigned char *
 * so that UTF-8 survives. U() gives a string literal (or char buffer) that
 * type; the u* helpers are the unsigned char * equivalents of the string.h
 * functions the tests need. */
#define U(s)    ((const unsigned char *)(s))
#define CS(s)   ((const char *)(s))   /* for printf-style %s only */


#define PERROR(...)   do { \
  fprintf (stderr, "%s:%i [%s()]: ", __FILE__, __LINE__, __func__); \
  fprintf (stderr, __VA_ARGS__); \
} while (0)


static int dumperr (struct xtree_errobj_t *err)
{
  if (err->libcode || err->syscode) {
    xtree_errobj_dump (err, stdout);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

#if 0
static int ustrcmp (const unsigned char *a, const unsigned char *b)
{
  return strcmp ((const char *)a, (const char *)b);
}
#endif


/* ------------------------------------------------------------------
 * Tests for xtree_gtml_scan()
 * ------------------------------------------------------------------ */


#if 0
static unsigned char *makestr (const unsigned char **sa)
{
  bool error = true;
  unsigned char *ret = NULL;
  ds_strbuilder_t *sb = ds_strbuilder_new ((unsigned char *)"");

  for (size_t i=0; sa[i]; i++) {
    if (!(ds_strbuilder_append (sb, sa[i], "\n", NULL)))
      goto cleanup;
  }

  ret = (unsigned char *)ds_strbuilder_build (sb);
  error = false;

cleanup:
  ds_strbuilder_del (sb);
  if (error) {
    free (ret);
    ret = NULL;
  }
  return ret;
}
#endif

static int test_gtml_scan_happy (void)
{
  int ret = EXIT_FAILURE;


  static const struct {
    int lineno;
    const char *name;
    xtree_scan_token_t *(*fptr) (struct xtree_errobj_t *, xtree_reader_t *);
    enum xtree_gtml_token_id_t id;
    const char *input;
    const char *output;
    int remaining;
  } tests[] = {
    {
      __LINE__,
      "whitespace",   xtree_gtml_scan_wspace,     xtree_gtml_token_WSPACE,
      " \n \r\n\t \f <....",
      " \n \r\n\t \f ",
      '<',
    },
    {
      __LINE__,
      "equal1",        xtree_gtml_scan_equal,      xtree_gtml_token_EQUAL,
      "=def",
      "=",
      'd',
    },
    {
      __LINE__,
      "cdata",        xtree_gtml_scan_cdata,      xtree_gtml_token_CDATA,
      "<![CDATA[ <something goes here> ]]>s",
      " <something goes here> ",
      's',
    },
    {
      __LINE__,
      "tagname1",      xtree_gtml_scan_tagname,    xtree_gtml_token_TAGNAME,
      "<test-tagname name1=value1 />",
      "test-tagname",
      ' ',
    },
    {
      __LINE__,
      "tagname2",      xtree_gtml_scan_tagname,    xtree_gtml_token_TAGNAME,
      "<test-tagname>",
      "test-tagname",
      '>',
    },
    {
      __LINE__,
      "tagname3",   xtree_gtml_scan_tagname, xtree_gtml_token_TAGNAME,
      "<br/>",
      "br",
      '/',
    },
    {
      __LINE__,
      "tagname4",   xtree_gtml_scan_tagname, xtree_gtml_token_TAGNAME,
      "<a\nx>",
      "a",
      '\n',
    },
    {
      __LINE__,
      "close-tag1",     xtree_gtml_scan_close_tag,  xtree_gtml_token_CLOSE_TAG,
      "</tagname> ",
      "tagname",
      ' ',
    },
    {
      __LINE__,
      "close-tag2",     xtree_gtml_scan_close_tag,  xtree_gtml_token_CLOSE_TAG,
      "</tagname   >s",
      "tagname",
      's',
    },
    {
      __LINE__,
      "attr-name",    xtree_gtml_scan_attr_name,  xtree_gtml_token_ATTR_NAME,
      " name1=value1 />",
      "name1",
      '=',
    },
    {
      __LINE__,
      "attr-name2",   xtree_gtml_scan_attr_name, xtree_gtml_token_ATTR_NAME,
      " x y>",
      "x",
      ' ',
    },
    {
      __LINE__,
      "attr-name3",   xtree_gtml_scan_attr_name, xtree_gtml_token_ATTR_NAME,
      " x>",
      "x",
      '>',
    },
    {
      __LINE__,
      "attr-name4",   xtree_gtml_scan_attr_name, xtree_gtml_token_ATTR_NAME,
      " x/>",
      "x",
      '/',
    },
    {
      __LINE__,
      "attr-value1",  xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "value1 />",
      "value1",
      ' ',
    },
    {
      __LINE__,
      "attr-value2",  xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "value2/>",
      "value2",
      '/',
    },
    {
      __LINE__,
      "attr-value3",  xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "'value\"3\"' />",
      "value\"3\"",
      ' ',
    },
    {
      __LINE__,
      "attr-value4",  xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "\"value'4'\" />",
      "value'4'",
      ' ',
    },
    {
      __LINE__,
      "attr-value5",   xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "v>",
      "v",
      '>',
    },
    {
      __LINE__,
      "attr-value6",   xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "\"a b\">",
      "a b",
      '>',
    },
    {
      __LINE__,
      "attr-value7",   xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "\"\">",
      "",
      '>',
    },
    {
      __LINE__,
      "attr-value8",   xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      ">",
      "",
      '>',
    },
    {
      __LINE__,
      "attr-value9",   xtree_gtml_scan_attr_value, xtree_gtml_token_ATTR_VALUE,
      "/>",
      "",
      '/',
    },
    {
      __LINE__,
      "self-closing1",  xtree_gtml_scan_sclosing, xtree_gtml_token_SCLOSING,
      "/>s",
      "",
      's',
    },
    {
      __LINE__,
      "self-closing2",  xtree_gtml_scan_sclosing, xtree_gtml_token_SCLOSING,
      "   />s",
      "",
      's',
    },
    {
      __LINE__,
      "gt1",         xtree_gtml_scan_gt, xtree_gtml_token_GT,
      "> ",
      ">",
      ' ',
    },
    {
      __LINE__,
      "gt2",         xtree_gtml_scan_gt, xtree_gtml_token_GT,
      "  >",
      ">",
      EOF,
    },
    {
      __LINE__,
      "content1",    xtree_gtml_scan_content,    xtree_gtml_token_CONTENT,
      " inner content < to be ignored",
      " inner content ",
      '<',
    },
    {
      __LINE__,
      "content2",     xtree_gtml_scan_content,    xtree_gtml_token_CONTENT,
      " inner content &amp; to be ignored",
      " inner content ",
      '&',
    },
    {
      __LINE__,
      "content3",     xtree_gtml_scan_content, xtree_gtml_token_CONTENT,
      "text",
      "text",
      EOF,
    },
    {
      __LINE__,
      "content4",     xtree_gtml_scan_content, xtree_gtml_token_CONTENT,
      "a > b\nc<",
      "a > b\nc",
      '<',
    },
    {
      __LINE__,
      "ecode",        xtree_gtml_scan_ecode,      xtree_gtml_token_ECODE,
      "&foo; s",
      "foo",
      ' ',
    },
    {
      __LINE__,
      "comment1",     xtree_gtml_scan_comment,    xtree_gtml_token_COMMENT,
      "<!-- a comment --> extra content",
      " a comment ",
      ' ',
    },
    {
      __LINE__,
      "comment2",     xtree_gtml_scan_comment,    xtree_gtml_token_COMMENT,
      "<!-- a comment --> --> extra content",
      " a comment ",
      ' ',
    },
    {
      __LINE__,
      "directive",    xtree_gtml_scan_directive,  xtree_gtml_token_DIRECTIVE,
      "<? <some> <dir> goes <here> ?> s",
      " <some> <dir> goes <here> ",
      ' ',
    },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_scan_token_t *token = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  for (size_t i=0; i < ntests; i++) {
    // Setup a reader for input
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i [test %s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", tests[i].name);
      goto cleanup;
    }

    // Scan the next expected token, then compare it
    xtree_scan_token_free (&token);
    if (!(token = tests[i].fptr (&err, reader))) {
      PERROR ("line %i: [test %s]: Failed to scan\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    int got_id = xtree_scan_token_id (token);
    const unsigned char *got_text = xtree_scan_token_text (token);

    const char *msg = NULL;
    if ((strcmp ((char *)got_text, tests[i].output)) != 0) {
      msg = "Wrong text";
    }
    if (got_id != tests[i].id) {
      msg = "Wrong ID";
    }
    if (msg) {
      PERROR ("line %i: test [%s]: error\nExpected `%s`: `%s`\nGot `%s`: `%s`\n",
              tests[i].lineno,
              tests[i].name,
              xtree_gtml_token_id_str (tests[i].id),
              tests[i].output,
              xtree_gtml_token_id_str (got_id),
              got_text);
      goto cleanup;
    }

    // Ensure we have the correct remaining characters in the reader
    int peeked = xtree_reader_peek (reader);
    if (peeked != tests[i].remaining) {
        if (tests[i].remaining == EOF) {
            PERROR ("line %i: test [%s]: expected EOF, got 0x%02x instead\n",
                    tests[i].lineno, tests[i].name, peeked);
        } else if (peeked == EOF) {
            PERROR ("line %i: test [%s]: expected 0x%02x, got EOF instead\n",
                    tests[i].lineno, tests[i].name, tests[i].remaining);
        } else {
            PERROR ("line %i: test [%s]: expected `%c` 0x%02x remaining, got `%c` 0x%02x instead\n",
                    tests[i].lineno,
                    tests[i].name,
                    tests[i].remaining, tests[i].remaining,
                    peeked, peeked);
        }
        goto cleanup;
    }
    printf ("[%30s]: passed\n", tests[i].name);
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  xtree_scan_token_free (&token);
  return ret;
}

/* These must match the numeric values in enum xtree_node_type_t */
#define TYPE_UNKNOWN  "0"
#define TYPE_ATOM     "1"
#define TYPE_LIST     "2"

/* Pieces of the dump; `in` is the indent, one space per level */
#define HEADER(in,name,type,parent,nattrs)      \
  in "node:         (" name ")\n"               \
  in "node:type     [" type "]\n"               \
  in "node:parent   [" parent "]\n"             \
  in "node:nattrs     " nattrs "\n"
#define ATTR(in,elem,key,value)  in "node:" elem ":attr[" key ":" value "]\n"
#define NCHILDREN(in,n)          in "node:nchildren  " n "\n"
#define ATOM(in,name,parent,value)              \
  HEADER (in, name, TYPE_ATOM, parent, "0")     \
  in "node:value  [" value "]\n"

#define ROOT(n)                                 \
  HEADER ("", "#root", TYPE_LIST, "No parent", "0") NCHILDREN ("", n)
#define ELEMENT(in,name,parent,nattrs)          \
  HEADER (in, name, TYPE_LIST, parent, nattrs)

#define TEXT(in,parent,v)        ATOM (in, "#text",      parent, v)
#define ECODE(in,parent,v)       ATOM (in, "#entity",    parent, v)
#define COMMENT(in,parent,v)     ATOM (in, "#comment",   parent, v)
#define CDATA(in,parent,v)       ATOM (in, "#cdata",     parent, v)
#define DIRECTIVE(in,parent,v)   ATOM (in, "#directive", parent, v)


static int test_gtml_parse_happy (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
    const char *output;
  } tests[] = {
    /* Content */
    { __LINE__, "content", "hello",
      ROOT ("1")
      TEXT (" ", "#root", "hello")
    },

#if 1
    /* Elements */
    { __LINE__, "self-closing1", "<br/>",
      ROOT ("1")
      ELEMENT (" ", "br", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "self-closing2", "<br   />",
      ROOT ("1")
      ELEMENT (" ", "br", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "empty-element", "<a></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "tag-wspace", "<a   ></a   >",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "element-content", "<a>hi</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "hi")
    },

    /* Attributes */
    { __LINE__, "attr-unquoted", "<a x=v></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "v")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-double", "<a x=\"a b\"></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a b")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-single", "<a x='a b'></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a b")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-no-value1", "<a x></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-no-value2", "<a x/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-empty1", "<a x=></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-empty2", "<a x=/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-empty3", "<a x=\"\"></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-multiple", "<a x=1 y z='3' />",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "3")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "y", "")
      ATTR (" ", "a", "z", "3")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-newline", "<a\nx=1\n></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "1")
      NCHILDREN (" ", "0")
    },

    { __LINE__, "attr-two-equals", "<a x==1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "=1")
      NCHILDREN (" ", "0")
    },

    /* Structure */
    { __LINE__, "nested", "<a><b>x</b><c/></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "2")
      ELEMENT ("  ", "b", "a", "0")
      NCHILDREN ("  ", "1")
      TEXT ("   ", "b", "x")
      ELEMENT ("  ", "c", "a", "0")
      NCHILDREN ("  ", "0")
    },
    { __LINE__, "mixed-content", "<p>one <b>two</b> three</p>",
      ROOT ("1")
      ELEMENT (" ", "p", "#root", "0")
      NCHILDREN (" ", "3")
      TEXT ("  ", "p", "one ")
      ELEMENT ("  ", "b", "p", "0")
      NCHILDREN ("  ", "1")
      TEXT ("   ", "b", "two")
      TEXT ("  ", "p", " three")
    },
    { __LINE__, "wspace-only", "<p><b>one</b> <b>two</b></p>",
      ROOT ("1")
      ELEMENT (" ", "p", "#root", "0")
      NCHILDREN (" ", "3")
      ELEMENT ("  ", "b", "p", "0")
      NCHILDREN ("  ", "1")
      TEXT ("   ", "b", "one")
      TEXT ("  ", "p", " ")
      ELEMENT ("  ", "b", "p", "0")
      NCHILDREN ("  ", "1")
      TEXT ("   ", "b", "two")
    },
    { __LINE__, "forest", "<a/><b></b>",
      ROOT ("2")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
      ELEMENT (" ", "b", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Other nodes */
    { __LINE__, "ecode", "<a>x&amp;y</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "3")
      TEXT ("  ", "a", "x")
      ECODE ("  ", "a", "amp")
      TEXT ("  ", "a", "y")
    },
    { __LINE__, "comment", "<a><!-- c --></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      COMMENT ("  ", "a", " c ")
    },
    { __LINE__, "cdata", "<a><![CDATA[<b>]]></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      CDATA ("  ", "a", "<b>")
    },
#endif
    { __LINE__, "directive", "<?xml?><a/>",
      ROOT ("2")
      DIRECTIVE (" ", "#root", "xml")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *tree = NULL;
  xtree_node_t *parent = NULL;
  char *got = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  for (size_t i=0; i < ntests; i++) {
    // Setup a reader for input
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i: [test %s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", tests[i].name);
      goto cleanup;
    }

    // Parse the input
    xtree_node_free (&parent);
    if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if (!(tree = xtree_gtml_parse (&err, parent, reader, MAX_DEPTH))) {
      PERROR ("line %i: [test %s]: Failed to parse\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    // Dump the tree, then compare it
    free (got);
    if (!(got = xtree_node_dump_str (parent, 0))) {
      PERROR ("line %i: [test %s]: Failed to dump the tree\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    if ((strcmp (got, tests[i].output)) != 0) {
      PERROR ("\nline %i: [test %s]\n"
              "Input ---\n%s\n---\n"
              "Expected >>>\n%s\n>>>\n"
              "Got <<<\n%s\n<<<\n",
              tests[i].lineno,
              tests[i].name,
              tests[i].input,
              tests[i].output,
              got);
      goto cleanup;
    }
    printf ("[%30s]: passed\n", tests[i].name);
  }

  ret = EXIT_SUCCESS;

cleanup:
  free (got);
  xtree_node_free (&parent);
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  return ret;
}

static int test_gtml_parse_edge (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
    const char *output;
  } tests[] = {
    /* Empty and whitespace-only documents */
    { __LINE__, "empty-input", "",
      ROOT ("0")
    },
    { __LINE__, "only-wspace", " \n\t ",
      ROOT ("1")
      TEXT (" ", "#root", " \n\t ")
    },
    { __LINE__, "root-wspace", " <a/>\n",
      ROOT ("3")
      TEXT (" ", "#root", " ")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
      TEXT (" ", "#root", "\n")
    },

    /* Names */
    { __LINE__, "name-digit", "<h1></h1>",
      ROOT ("1")
      ELEMENT (" ", "h1", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-hyphen", "<my-tag></my-tag>",
      ROOT ("1")
      ELEMENT (" ", "my-tag", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "same-name", "<a><a></a></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      ELEMENT ("  ", "a", "a", "0")
      NCHILDREN ("  ", "0")
    },

    /* Whitespace inside tags */
    { __LINE__, "slash-newline", "<a\n/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "close-newline", "<a></a\n>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Characters that look like markup */
    { __LINE__, "bare-gt", "a > b",
      ROOT ("1")
      TEXT (" ", "#root", "a > b")
    },
    { __LINE__, "attr-markup", "<a x='<b/>'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "<b/>")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-hash", "<a href='#top'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "href", "#top")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "text-hash", "<a>#1</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "#1")
    },

    /* Entities */
    { __LINE__, "entity-alone", "&amp;",
      ROOT ("1")
      ECODE (" ", "#root", "amp")
    },
    { __LINE__, "entity-adjacent", "&lt;&gt;",
      ROOT ("2")
      ECODE (" ", "#root", "lt")
      ECODE (" ", "#root", "gt")
    },
    { __LINE__, "entity-wspace", "&lt; &gt;",
      ROOT ("3")
      ECODE (" ", "#root", "lt")
      TEXT (" ", "#root", " ")
      ECODE (" ", "#root", "gt")
    },

    /* Comments, CDATA and directives */
    { __LINE__, "comment-empty", "<!---->",
      ROOT ("1")
      COMMENT (" ", "#root", "")
    },
    { __LINE__, "comment-markup", "<!-- </a> &x; -->",
      ROOT ("1")
      COMMENT (" ", "#root", " </a> &x; ")
    },
    { __LINE__, "comment-split", "x<!--c-->y",
      ROOT ("3")
      TEXT (" ", "#root", "x")
      COMMENT (" ", "#root", "c")
      TEXT (" ", "#root", "y")
    },
    { __LINE__, "cdata-empty", "<![CDATA[]]>",
      ROOT ("1")
      CDATA (" ", "#root", "")
    },
    { __LINE__, "cdata-brackets", "<![CDATA[a]]b]]>",
      ROOT ("1")
      CDATA (" ", "#root", "a]]b")
    },
    { __LINE__, "cdata-entity", "<![CDATA[&amp;]]>",
      ROOT ("1")
      CDATA (" ", "#root", "&amp;")
    },
    { __LINE__, "directive-gt", "<?a > b?>",
      ROOT ("1")
      DIRECTIVE (" ", "#root", "a > b")
    },

    /* UTF-8 */
    { __LINE__, "utf8", "<a t='\xc3\xa9'>\xe2\x82\xac</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "t", "\xc3\xa9")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "\xe2\x82\xac")
    },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent = NULL;
  char *got = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  for (size_t i=0; i < ntests; i++) {
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i: [test %s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", tests[i].name);
      goto cleanup;
    }

    xtree_node_free (&parent);
    if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if (!(xtree_gtml_parse (&err, parent, reader, MAX_DEPTH))) {
      PERROR ("line %i: [test %s]: Failed to parse\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    free (got);
    if (!(got = xtree_node_dump_str (parent, 0))) {
      PERROR ("line %i: test [%s]: Failed to dump the tree\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    if ((strcmp (got, tests[i].output)) != 0) {
      PERROR ("\nline %i: [test %s]\n---\n%s\n---\n: error\nExpected:\n%s\nGot:\n%s\n",
              tests[i].lineno,
              tests[i].name, tests[i].input, tests[i].output, got);
      goto cleanup;
    }
    printf ("[%30s]: passed\n", tests[i].name);
  }

  ret = EXIT_SUCCESS;

cleanup:
  free (got);
  xtree_node_free (&parent);
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  return ret;
}

/* Parse `input`, which must fail with error code `expected` */
static bool parse_must_fail (int lineno, const char *name, const char *input,
                             enum xtree_errcode_t expected, size_t max_depth)
{
  bool ret = false;
  struct xtree_errobj_t err = {};
  xtree_reader_t *reader = NULL;
  xtree_node_t *parent = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("line %i: test [%s]: Failed to init the error object\n", lineno, name);
    goto cleanup;
  }
  if (!(reader = xtree_reader_str ("inline source", U(input)))) {
    PERROR ("line %i: test [%s]: Failed to create a reader for the string\n", lineno, name);
    goto cleanup;
  }
  if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
    PERROR ("line %i: test [%s]: Failed to create root node\n", lineno, name);
    goto cleanup;
  }

  /* `input` is truncated in messages because the depth input is huge */
  xtree_gtml_parse (&err, parent, reader, max_depth);

  if (err.libcode != expected) {
    /* xtree_errcode_str() may reuse a static buffer, so print separately */
    PERROR ("line %i: test [%s]: `%.80s`\n", lineno, name, input);
    fprintf (stderr, "Expected: %s\n", xtree_errcode_str (expected));
    fprintf (stderr, "Got:      %s\n", xtree_errcode_str (err.libcode));
    xtree_errobj_dump (&err, stderr);
    goto cleanup;
  }
  printf ("[%30s]: passed\n", name);
  ret = true;

cleanup:
  xtree_node_free (&parent);
  xtree_reader_free (&reader);
  xtree_errobj_reset (&err, 0);
  return ret;
}

static int test_gtml_parse_fail (void)
{
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
    enum xtree_errcode_t code;
  } tests[] = {
#define FAILS(name,input,code)   { __LINE__, name, input, code }
    /* Bad tag names */
    FAILS ("name-empty",      "<>",               xtree_errcode_INVALID_TAGNAME),
    FAILS ("name-empty-pair", "<></>",            xtree_errcode_INVALID_TAGNAME),
    FAILS ("name-space",      "< a></a>",         xtree_errcode_INVALID_TAGNAME),
    FAILS ("name-hash-lead",  "<#comment>",       xtree_errcode_INVALID_TAGNAME),
    FAILS ("name-hash-mid",   "<a#b>",            xtree_errcode_INVALID_ATTR_NAME),
    FAILS ("bare-lt",         "a < b",            xtree_errcode_INVALID_TAGNAME),
    FAILS ("bare-lt-slash",   "<p>a < b/></p>",   xtree_errcode_INVALID_TAGNAME),
    FAILS ("close-empty",     "<a></>",           xtree_errcode_UNTERMINATED_TAG),

    /* Bad attributes */
    FAILS ("attr-no-name",    "<a =\"1\"/>",      xtree_errcode_INVALID_ATTR_NAME),

    /* Mismatched and unclosed elements */
    FAILS ("close-only",      "</a>",             xtree_errcode_MISMATCHED_TAG),
    FAILS ("close-extra",     "<a></a></a>",      xtree_errcode_MISMATCHED_TAG),
    FAILS ("close-wrong",     "<a></b>",          xtree_errcode_MISMATCHED_TAG),
    FAILS ("close-prefix",    "<ab></a>",         xtree_errcode_MISMATCHED_TAG),
    FAILS ("close-crossed",   "<a><b></a></b>",   xtree_errcode_MISMATCHED_TAG),
    FAILS ("unclosed",        "<a>",              xtree_errcode_UNCLOSED_ELEMENT),
    FAILS ("unclosed-text",   "<a>text",          xtree_errcode_UNCLOSED_ELEMENT),
    FAILS ("unclosed-outer",  "<a><b></b>",       xtree_errcode_UNCLOSED_ELEMENT),

    /* Input ends inside a tag */
    FAILS ("tag-name-eof",    "<a",               xtree_errcode_INVALID_TAGNAME),
    FAILS ("tag-attr-eof",    "<a x",             xtree_errcode_INVALID_ATTR_NAME),
    FAILS ("tag-equal-eof",   "<a x=",            xtree_errcode_UNTERMINATED_TAG),
    FAILS ("tag-slash-eof",   "<a/",              xtree_errcode_UNTERMINATED_TAG),
    FAILS ("close-tag-eof",   "<a></a",           xtree_errcode_UNTERMINATED_TAG),

    /* Unterminated strings */
    FAILS ("string-single",   "<a x='1>",         xtree_errcode_UNTERMINATED_STRING),
    FAILS ("string-double",   "<a x=\"1/>",       xtree_errcode_UNTERMINATED_STRING),
    FAILS ("string-mixed",    "<a x=\"1'/>",      xtree_errcode_UNTERMINATED_STRING),

    /* Entities */
    FAILS ("ecode-eof",       "&amp",             xtree_errcode_UNTERMINATED_ECODE),
    FAILS ("ecode-bare",      "x & y",            xtree_errcode_UNTERMINATED_ECODE),
    FAILS ("ecode-empty",     "&;",               xtree_errcode_UNEXPECTED_TOKEN),

    /* Comments, CDATA and directives */
    FAILS ("comment-eof",     "<!-- c",           xtree_errcode_UNTERMINATED_COMMENT),
    FAILS ("comment-partial", "<!-- c --",        xtree_errcode_UNTERMINATED_COMMENT),
    FAILS ("cdata-eof",       "<![CDATA[x",       xtree_errcode_UNTERMINATED_CDATA),
    FAILS ("cdata-partial",   "<![CDATA[x]]",     xtree_errcode_UNTERMINATED_CDATA),
    FAILS ("directive-eof",   "<?xml",            xtree_errcode_UNTERMINATED_DIRECTIVE),
    FAILS ("directive-no-q",  "<?xml>",           xtree_errcode_UNTERMINATED_DIRECTIVE),
#undef FAILS
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  /* Run every case, so that all failures are reported in one go */
  size_t nfailed = 0;
  for (size_t i=0; i < ntests; i++) {
    if (!parse_must_fail (tests[i].lineno, tests[i].name, tests[i].input,
                          tests[i].code, MAX_DEPTH))
      nfailed++;
  }

  /* The depth limit is approximate, so test far beyond it: this many
   * correctly closed, nested elements must be refused. */
  static const size_t DEEP = 100000;
  char *deep = malloc ((DEEP * (sizeof "<a></a>" - 1)) + 1);
  if (!deep) {
    PERROR ("Failed to allocate the depth test input\n");
    return EXIT_FAILURE;
  }
  char *p = deep;
  for (size_t i=0; i < DEEP; i++, p += 3)
    memcpy (p, "<a>", 3);
  for (size_t i=0; i < DEEP; i++, p += 4)
    memcpy (p, "</a>", 4);
  *p = 0;

  if (!parse_must_fail (__LINE__, "depth", deep, xtree_errcode_DEPTH_EXCEEDED, MAX_DEPTH))
    nfailed++;
  free (deep);

  if (nfailed) {
    PERROR ("%zu failure cases did not behave as expected\n", nfailed);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}










static int test_gtml_spec_accept (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
    const char *output;
  } tests[] = {
    /* Names */
    { __LINE__, "name-upper", "<A/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-underscore", "<a_b/>",
      ROOT ("1")
      ELEMENT (" ", "a_b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-colon", "<x:y/>",
      ROOT ("1")
      ELEMENT (" ", "x:y", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-dot", "<a.b/>",
      ROOT ("1")
      ELEMENT (" ", "a.b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-lead-digit", "<1a/>",
      ROOT ("1")
      ELEMENT (" ", "1a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-lead-hyphen", "<-a/>",
      ROOT ("1")
      ELEMENT (" ", "-a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "name-utf8", "<\xc3\xa9/>",
      ROOT ("1")
      ELEMENT (" ", "\xc3\xa9", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Case: names are lower-cased, values are not */
    { __LINE__, "case-open", "<A></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "case-close", "<a></A>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "case-attr", "<Ab Cd=Ef/>",
      ROOT ("1")
      ELEMENT (" ", "ab", "#root", "1")
      ATTR (" ", "ab", "cd", "ef")
      NCHILDREN (" ", "0")
    },

    /* Attributes */
    { __LINE__, "attr-adjacent", "<a x='1'y='2'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "y", "2")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-unq-chars", "<a x=a\"b<c&d></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a\"b<c&d")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-entity", "<a x=\"&amp;\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "&amp;")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-duplicate", "<a x=1 x=2/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "x", "2")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-dup-case", "<a x=1 X=2/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "x", "2")
      NCHILDREN (" ", "0")
    },

    /* Entities are stored unchanged */
    { __LINE__, "ecode-decimal", "&#233;",
      ROOT ("1")
      ECODE (" ", "#root", "#233")
    },
    { __LINE__, "ecode-hex", "&#xE9;",
      ROOT ("1")
      ECODE (" ", "#root", "#xe9")
    },
    { __LINE__, "ecode-space", "&a b;",
      ROOT ("1")
      ECODE (" ", "#root", "a b")
    },
    { __LINE__, "ecode-markup", "&<a>;",
      ROOT ("1")
      ECODE (" ", "#root", "<a>")
    },

    /* Backslash escapes in quoted values */
    { __LINE__, "esc-double", "<a x=\"\\\"\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "\"")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "esc-single", "<a x='\\''/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "'")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "esc-backslash", "<a x=\"\\\\\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "\\")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "esc-ordinary", "<a x=\"\\n\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "n")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "esc-newline", "<a x=\"1\\\n2\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "1\n2")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "esc-cr", "<a x=\"1\\\r2\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "1\r2")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "unq-backslash", "<a x=a\\b></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a\\b")
      NCHILDREN (" ", "0")
    },

    /* Punctuation in element names */
    { __LINE__, "elem-lt", "<a<b></a<b>",
      ROOT ("1")
      ELEMENT (" ", "a<b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-equal", "<a=b></a=b>",
      ROOT ("1")
      ELEMENT (" ", "a=b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-amp", "<a&b></a&b>",
      ROOT ("1")
      ELEMENT (" ", "a&b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-squote", "<a'b></a'b>",
      ROOT ("1")
      ELEMENT (" ", "a'b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-dquote", "<a\"b></a\"b>",
      ROOT ("1")
      ELEMENT (" ", "a\"b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-bslash", "<a\\b></a\\b>",
      ROOT ("1")
      ELEMENT (" ", "a\\b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-bang", "<a!b></a!b>",
      ROOT ("1")
      ELEMENT (" ", "a!b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "elem-quest", "<a?b></a?b>",
      ROOT ("1")
      ELEMENT (" ", "a?b", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Punctuation in attribute names */
    { __LINE__, "attr-lt", "<a <x=1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "<x", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-amp", "<a &x=1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "&x", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-squote", "<a 'x=1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "'x", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-dquote", "<a \"x=1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "\"x", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "attr-bslash", "<a \\x=1/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "\\x", "1")
      NCHILDREN (" ", "0")
    },

    /* Whitespace, line endings and non-ASCII case */
    { __LINE__, "wspace-vtab", "<a\vx=1\vy\v></a\v>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "y", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "text-crlf", "1\r\n2",
      ROOT ("1")
      TEXT (" ", "#root", "1\r\n2")
    },
    { __LINE__, "text-cr", "1\r2",
      ROOT ("1")
      TEXT (" ", "#root", "1\r2")
    },
    { __LINE__, "nonascii-case", "<\xc3\x89/>",
      ROOT ("1")
      ELEMENT (" ", "\xc3\x89", "#root", "0")
      NCHILDREN (" ", "0")
    },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent = NULL;
  char *got = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  for (size_t i=0; i < ntests; i++) {
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i: [test %s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", tests[i].name);
      goto cleanup;
    }

    xtree_node_free (&parent);
    if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if (!(xtree_gtml_parse (&err, parent, reader, MAX_DEPTH))) {
      PERROR ("line %i: [test %s]: Failed to parse\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    free (got);
    if (!(got = xtree_node_dump_str (parent, 0))) {
      PERROR ("line %i: test [%s]: Failed to dump the tree\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    if ((strcmp (got, tests[i].output)) != 0) {
      PERROR ("\nline %i: [test %s]\n---\n%s\n---\n: error\nExpected:\n%s\nGot:\n%s\n",
              tests[i].lineno,
              tests[i].name, tests[i].input, tests[i].output, got);
      goto cleanup;
    }
    printf ("[%30s]: passed\n", tests[i].name);
  }

  ret = EXIT_SUCCESS;

cleanup:
  free (got);
  xtree_node_free (&parent);
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  return ret;
}

/* The specification says what is rejected, not which error is reported */
static int test_gtml_spec_reject (void)
{
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
  } tests[] = {
    { __LINE__, "space-both-eq", "<a x = \"1\"></a>" },
    { __LINE__, "space-before-eq", "<a x =\"1\"></a>" },
    { __LINE__, "space-after-eq", "<a x= \"1\"></a>" },
    { __LINE__, "unq-slash", "<a href=/x/y></a>" },
    { __LINE__, "doctype", "<!DOCTYPE html>" },
    { __LINE__, "close-lead-ws", "<a></ a>" },
    { __LINE__, "close-attr", "<a></a x>" },
    { __LINE__, "slash-space", "<a / >" },
    { __LINE__, "void-element", "<br>" },
    { __LINE__, "implied-close", "<ul><li>a<li>b</ul>" },
    { __LINE__, "raw-text", "<script>a < b && c</script>" },
    { __LINE__, "empty-then-space", "<a x= ></a>" },
    { __LINE__, "elem-bang-lead", "<!a/>" },
    { __LINE__, "elem-quest-lead", "<?a/>" },
    { __LINE__, "elem-hash", "<a#b/>" },
    { __LINE__, "attr-hash", "<a x#y/>" },
    { __LINE__, "nonascii-match", "<\xc3\x89></\xc3\xa9>" },
    { __LINE__, "esc-closing", "<a x=\"\\\"/>" },
    { __LINE__, "esc-eof", "<a x=\"\\" },
    // This cannot be rejected: BOMs are not recognised as BOMs, but that does
    // not mean that they are rejected. They are stored as any other content.
    // { __LINE__, "bom", "\xef\xbb\xbf<a/>" },
    // The spec does not reject arbitrary byte sequences; they are stored as
    // content, regardless of whether they are UTF8, UTF16, or something else.
    // { __LINE__, "utf8-bad-byte", "<a>\xff</a>" },
    // { __LINE__, "utf8-truncated", "<a>\xc3</a>" },
    // { __LINE__, "utf8-overlong", "<a>\xc0\xaf</a>" },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  size_t nfailed = 0;
  for (size_t i=0; i < ntests; i++) {
    struct xtree_errobj_t err = {};
    xtree_reader_t *reader = NULL;
    xtree_node_t *parent = NULL;
    bool passed = false;

    if (!(xtree_errobj_reset (&err, 1024))) {
      PERROR ("line %i: test [%s]: Failed to init the error object\n",
              tests[i].lineno, tests[i].name);
    } else if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i: test [%s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
    } else if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: test [%s]: Failed to create root node\n",
              tests[i].lineno, tests[i].name);
    } else {
      xtree_gtml_parse (&err, parent, reader, MAX_DEPTH);
      if (!err.libcode || err.libcode == xtree_errcode_OOM) {
        PERROR ("line %i: test [%s]: `%s` was not rejected\n",
                tests[i].lineno, tests[i].name, tests[i].input);
      } else {
        passed = true;
        printf ("[%30s]: passed\n", tests[i].name);
      }
    }
    if (!passed)
      nfailed++;

    xtree_node_free (&parent);
    xtree_reader_free (&reader);
    xtree_errobj_reset (&err, 0);
  }

  if (nfailed) {
    PERROR ("%zu rejection cases did not behave as expected\n", nfailed);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

/*
 * test_gtml_spec_gaps
 *
 * Tests the gaps identified during spec review that have been resolved.
 * Unresolved gap: the EOF / \xff sentinel convention.  Options:
 *
 *   a) Declare \xff as regular content.  The \xff used as an EOF sentinel
 *      in scan-test "remaining" fields is a test-only convention and has
 *      no meaning in the language; any byte, including \xff, is stored
 *      verbatim as content.  This is the behaviour implied by the
 *      commented-out utf8-bad-byte tests in test_gtml_spec_reject().
 *
 *   b) Reject \xff (and other invalid UTF-8 lead/continuation bytes) as
 *      malformed input.  This requires a UTF-8 validation pass and a
 *      new error code.  Arbitrary byte sequences would no longer be
 *      silently stored.
 *
 *   c) Reserve \xff as an internal EOF marker and reject it in real
 *      input to prevent ambiguity.  This constrains the input charset
 *      (no raw \xff bytes) but removes the ambiguity between "end of
 *      input" and "the byte \xff" that the scan tests currently rely on.
 *
 * None of the above is tested here.
 */
static int test_gtml_spec_gaps (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;

  /* ---- Acceptance cases ---- */
  static const struct {
    int lineno;
    const char *name;
    const char *input;
    const char *output;
  } accept[] = {
    /* Non-boundary characters in element names.
       Boundary characters (whitespace, >, /, #) are tested elsewhere;
       these verify that other punctuation is accepted verbatim. */
    { __LINE__, "gap-tag-tilde", "<a~b></a~b>",
      ROOT ("1")
      ELEMENT (" ", "a~b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-at", "<a@b></a@b>",
      ROOT ("1")
      ELEMENT (" ", "a@b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-percent", "<a%b></a%b>",
      ROOT ("1")
      ELEMENT (" ", "a%b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-caret", "<a^b></a^b>",
      ROOT ("1")
      ELEMENT (" ", "a^b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-plus", "<a+b></a+b>",
      ROOT ("1")
      ELEMENT (" ", "a+b", "#root", "0")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-paren", "<a(b></a(b>",
      ROOT ("1")
      ELEMENT (" ", "a(b", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Non-boundary characters in attribute names */
    { __LINE__, "gap-attr-tilde", "<a ~b=1></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "~b", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-attr-at", "<a @b=1></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "@b", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-attr-percent", "<a %b=1></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "%b", "1")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-attr-plus", "<a +b=1></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "+b", "1")
      NCHILDREN (" ", "0")
    },

    /* Boundary characters terminate names: \f and bare \r are whitespace
       inside tags, so they end the tag name and start attribute scanning.
       \v is already covered by wspace-vtab; \f and bare \r are not. */
    { __LINE__, "gap-tag-boundary-ff", "<a\fb></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "b", "")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-tag-boundary-cr", "<a\rb></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "b", "")
      NCHILDREN (" ", "0")
    },

    /* Content is stored verbatim: \v and \f in content are not normalised */
    { __LINE__, "gap-content-vtab", "<a>\v</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "\v")
    },
    { __LINE__, "gap-content-ff", "<a>\f</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "\f")
    },

    /* Backslash escape: general rule, no exceptions.
       Any character after \ is read verbatim; the \ itself is dropped.
       These test characters not yet covered, and cross-quote-type cases. */
    { __LINE__, "gap-esc-lt", "<a x=\"\\<\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "<")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-esc-gt", "<a x=\"\\>\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", ">")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-esc-amp", "<a x=\"\\&\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "&")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-esc-hash", "<a x=\"\\#\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "#")
      NCHILDREN (" ", "0")
    },
    { __LINE__, "gap-esc-space", "<a x=\"\\ \"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", " ")
      NCHILDREN (" ", "0")
    },
    /* \" inside a single-quoted string (the escape is processed even
       though " is not the delimiter) */
    { __LINE__, "gap-esc-dquote-in-sq", "<a x='\\\"'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "\"")
      NCHILDREN (" ", "0")
    },
    /* \' inside a double-quoted string (mirror of the above) */
    { __LINE__, "gap-esc-squote-in-dq", "<a x=\"\\'\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "'")
      NCHILDREN (" ", "0")
    },
    /* \\ in a single-quoted string (mirror of esc-backslash) */
    { __LINE__, "gap-esc-bslash-in-sq", "<a x='\\\\'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "\\")
      NCHILDREN (" ", "0")
    },

    /* CDATA: content is verbatim; the first ]]> terminates.
       -- inside CDATA is not special. */
    { __LINE__, "gap-cdata-dashes", "<![CDATA[a -- b]]>",
      ROOT ("1")
      CDATA (" ", "#root", "a -- b")
    },
    /* CDATA terminates at the first ]]>; trailing ]]> is plain content */
    { __LINE__, "gap-cdata-first-close", "<![CDATA[a]]>b]]>",
      ROOT ("2")
      CDATA (" ", "#root", "a")
      TEXT (" ", "#root", "b]]>")
    },

    /* Comments: everything between <!-- and --> is saved verbatim.
       -- inside a comment is not special (only --> terminates). */
    { __LINE__, "gap-comment-dashes", "<!-- a -- b -->",
      ROOT ("1")
      COMMENT (" ", "#root", " a -- b ")
    },
    /* ]]> inside a comment is not special (only --> terminates) */
    { __LINE__, "gap-comment-brackets", "<!-- ]]> -->",
      ROOT ("1")
      COMMENT (" ", "#root", " ]]> ")
    },

    /* Directives: everything between <? and ?> is saved verbatim.
       A directive inside an element becomes a child node. */
    { __LINE__, "gap-directive-in-elem", "<a><?pi?></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      DIRECTIVE ("  ", "a", "pi")
    },
    /* Directive with complex content (quotes, spaces, =) — all verbatim */
    { __LINE__, "gap-directive-complex", "<?xml version=\"1.0\"?>",
      ROOT ("1")
      DIRECTIVE (" ", "#root", "xml version=\"1.0\"")
    },
  };
  static const size_t naccept = sizeof accept / sizeof accept[0];

  /* ---- Rejection cases ---- */
  static const struct {
    int lineno;
    const char *name;
    const char *input;
  } reject[] = {
    /* Only --> terminates a comment; --!> does not (unlike HTML5) */
    { __LINE__, "gap-comment-bang-close", "<!-- c --!>" },

    /* / is a boundary character for tag names.  After /, only > (with
       optional leading whitespace) is valid as />.  A non-> character
       after / is a rejection. */
    { __LINE__, "gap-tag-slash-mid", "<a/b>" },
  };
  static const size_t nreject = sizeof reject / sizeof reject[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent = NULL;
  char *got = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  /* Acceptance cases */
  for (size_t i = 0; i < naccept; i++) {
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(accept[i].input)))) {
      PERROR ("line %i: [test %s]: Failed to create a reader for the string\n",
              accept[i].lineno, accept[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", accept[i].name);
      goto cleanup;
    }

    xtree_node_free (&parent);
    if (!(parent = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node\n",
              accept[i].lineno, accept[i].name);
      goto cleanup;
    }
    if (!(xtree_gtml_parse (&err, parent, reader, MAX_DEPTH))) {
      PERROR ("line %i: [test %s]: Failed to parse\n",
              accept[i].lineno, accept[i].name);
      goto cleanup;
    }

    free (got);
    if (!(got = xtree_node_dump_str (parent, 0))) {
      PERROR ("line %i: test [%s]: Failed to dump the tree\n",
              accept[i].lineno, accept[i].name);
      goto cleanup;
    }

    if ((strcmp (got, accept[i].output)) != 0) {
      PERROR ("\nline %i: [test %s]\n---\n%s\n---\n: error\nExpected:\n%s\nGot:\n%s\n",
              accept[i].lineno,
              accept[i].name, accept[i].input, accept[i].output, got);
      goto cleanup;
    }
    printf ("[%30s]: passed\n", accept[i].name);
  }

  /* Rejection cases: the spec defines what is rejected, not which error
     is reported, so we only check that parsing fails. */
  size_t nfailed = 0;
  for (size_t i = 0; i < nreject; i++) {
    struct xtree_errobj_t rerr = {};
    xtree_reader_t *rreader = NULL;
    xtree_node_t *rparent = NULL;
    bool passed = false;

    if (!(xtree_errobj_reset (&rerr, 1024))) {
      PERROR ("line %i: test [%s]: Failed to init the error object\n",
              reject[i].lineno, reject[i].name);
    } else if (!(rreader = xtree_reader_str ("inline source", U(reject[i].input)))) {
      PERROR ("line %i: test [%s]: Failed to create a reader for the string\n",
              reject[i].lineno, reject[i].name);
    } else if (!(rparent = xtree_node_new (&rerr, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: test [%s]: Failed to create root node\n",
              reject[i].lineno, reject[i].name);
    } else {
      xtree_gtml_parse (&rerr, rparent, rreader, MAX_DEPTH);
      if (!rerr.libcode || rerr.libcode == xtree_errcode_OOM) {
        PERROR ("line %i: test [%s]: `%s` was not rejected\n",
                reject[i].lineno, reject[i].name, reject[i].input);
      } else {
        passed = true;
        printf ("[%30s]: passed\n", reject[i].name);
      }
    }
    if (!passed)
      nfailed++;

    xtree_node_free (&rparent);
    xtree_reader_free (&rreader);
    xtree_errobj_reset (&rerr, 0);
  }

  if (nfailed) {
    PERROR ("%zu rejection cases did not behave as expected\n", nfailed);
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  free (got);
  xtree_node_free (&parent);
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  return ret;
}

static int test_gtml_roundtrip (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;

  static const struct {
    int lineno;
    const char *name;
    const char *input;
    const char *output;
  } tests[] = {
    /* Basic element with text content */
    { __LINE__, "rt-simple", "<a>hello</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "hello")
    },

    /* Nested elements */
    { __LINE__, "rt-nested", "<a><b><c/></b></a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      ELEMENT ("  ", "b", "a", "0")
      NCHILDREN ("  ", "1")
      ELEMENT ("   ", "c", "b", "0")
      NCHILDREN ("   ", "0")
    },

    /* Quoted attributes with text content */
    { __LINE__, "rt-attrs", "<a x=\"1\" y=\"2\">text</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "y", "2")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "text")
    },

    /* Unquoted attributes, self-closing */
    { __LINE__, "rt-attrs-unquoted", "<a x=1 y=2/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "2")
      ATTR (" ", "a", "x", "1")
      ATTR (" ", "a", "y", "2")
      NCHILDREN (" ", "0")
    },

    /* Empty attribute value */
    { __LINE__, "rt-empty-attr", "<a x=\"\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "")
      NCHILDREN (" ", "0")
    },

    /* Mixed content with entity (not decoded) */
    { __LINE__, "rt-mixed-entity", "<a>x &amp; y</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "3")
      TEXT ("  ", "a", "x ")
      ECODE ("  ", "a", "amp")
      TEXT ("  ", "a", " y")
    },

    /* Comment at root level */
    { __LINE__, "rt-comment", "<!-- c -->",
      ROOT ("1")
      COMMENT (" ", "#root", " c ")
    },

    /* CDATA with characters that look like markup */
    { __LINE__, "rt-cdata", "<![CDATA[< & >]]>",
      ROOT ("1")
      CDATA (" ", "#root", "< & >")
    },

    /* Directive at root level */
    { __LINE__, "rt-directive", "<?xml?>",
      ROOT ("1")
      DIRECTIVE (" ", "#root", "xml")
    },

    /* Forest: multiple root elements */
    { __LINE__, "rt-forest", "<a/><b/>",
      ROOT ("2")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "0")
      ELEMENT (" ", "b", "#root", "0")
      NCHILDREN (" ", "0")
    },

    /* Escaped double-quote in double-quoted value → attr value is a"b.
       The dump must re-escape this or switch to single quotes. */
    { __LINE__, "rt-esc-dquote", "<a x=\"a\\\"b\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a\"b")
      NCHILDREN (" ", "0")
    },

    /* Escaped single-quote in single-quoted value → attr value is a'b */
    { __LINE__, "rt-esc-squote", "<a x='a\\'b'/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a'b")
      NCHILDREN (" ", "0")
    },

    /* Escaped backslash → attr value is a\b.
       The dump MUST escape the backslash; if it outputs a\b the
       re-parse produces ab (backslash dropped). */
    { __LINE__, "rt-esc-backslash", "<a x=\"a\\\\b\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a\\b")
      NCHILDREN (" ", "0")
    },

    /* Value containing both quote types → attr value is a'b"c.
       The dump must escape one quote type regardless of its choice. */
    { __LINE__, "rt-esc-both", "<a x=\"a'b\\\"c\"/>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "a'b\"c")
      NCHILDREN (" ", "0")
    },

    /* > in text content (not special) */
    { __LINE__, "rt-text-gt", "<a>a > b</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "0")
      NCHILDREN (" ", "1")
      TEXT ("  ", "a", "a > b")
    },

    /* Numeric entity stored verbatim */
    { __LINE__, "rt-numeric-entity", "&#233;",
      ROOT ("1")
      ECODE (" ", "#root", "#233")
    },

    /* Everything in one document */
    { __LINE__, "rt-all", "<a x=\"1\"><!-- c --><b>t</b><![CDATA[d]]>&amp;</a>",
      ROOT ("1")
      ELEMENT (" ", "a", "#root", "1")
      ATTR (" ", "a", "x", "1")
      NCHILDREN (" ", "4")
      COMMENT ("  ", "a", " c ")
      ELEMENT ("  ", "b", "a", "0")
      NCHILDREN ("  ", "1")
      TEXT ("   ", "b", "t")
      CDATA ("  ", "a", "d")
      ECODE ("  ", "a", "amp")
    },
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent1 = NULL;
  xtree_node_t *parent2 = NULL;
  char *dump1 = NULL;
  char *dump2 = NULL;
  char *gtml = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  for (size_t i = 0; i < ntests; i++) {
    /* --- Step 1: Parse GTML(1) → tree(2) --- */
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("inline source", U(tests[i].input)))) {
      PERROR ("line %i: [test %s]: Failed to create a reader for the string\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader", tests[i].name);
      goto cleanup;
    }

    xtree_node_free (&parent1);
    if (!(parent1 = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if (!(xtree_gtml_parse (&err, parent1, reader, MAX_DEPTH))) {
      PERROR ("line %i: [test %s]: Failed to parse\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    /* --- Check 1: tree(2) matches expected --- */
    free (dump1);
    if (!(dump1 = xtree_node_dump_str (parent1, 0))) {
      PERROR ("line %i: test [%s]: Failed to dump tree(2)\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if ((strcmp (dump1, tests[i].output)) != 0) {
      PERROR ("\nline %i: [test %s] check 1 FAILED: tree(2) != expected\n"
              "Input ---\n%s\n---\n"
              "Expected >>>\n%s\n>>>\n"
              "Got <<<\n%s\n<<<\n",
              tests[i].lineno, tests[i].name,
              tests[i].input, tests[i].output, dump1);
      goto cleanup;
    }

    /* --- Step 2: Dump tree(2) → GTML(3) --- */
    free (gtml);
    if (!(gtml = xtree_gtml_parse_dump (&err, parent1, 0))) {
      PERROR ("line %i: [test %s]: xtree_gtml_parse_dump failed\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }

    /* --- Step 3: Parse GTML(3) → tree(4) --- */
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("dumped gtml", U(gtml)))) {
      PERROR ("line %i: [test %s]: Failed to create reader for dumped GTML\n",
              tests[i].lineno, tests[i].name);
      ERROR ((&err), xtree_errcode_OOM,
             "[%s]: Failed to init reader for dumped GTML", tests[i].name);
      goto cleanup;
    }

    xtree_node_free (&parent2);
    if (!(parent2 = xtree_node_new (&err, NULL, U("#root"), xtree_node_type_LIST))) {
      PERROR ("line %i: [test %s]: Failed to create root node for re-parse\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if (!(xtree_gtml_parse (&err, parent2, reader, MAX_DEPTH))) {
      PERROR ("\nline %i: [test %s]: Re-parse of dumped GTML failed\n"
              "Dumped GTML ---\n%.500s\n---\n",
              tests[i].lineno, tests[i].name, gtml);
      goto cleanup;
    }

    /* --- Check 2: tree(4) matches expected (and thus tree(2)) --- */
    free (dump2);
    if (!(dump2 = xtree_node_dump_str (parent2, 0))) {
      PERROR ("line %i: test [%s]: Failed to dump tree(4)\n",
              tests[i].lineno, tests[i].name);
      goto cleanup;
    }
    if ((strcmp (dump2, tests[i].output)) != 0) {
      PERROR ("\nline %i: [test %s] check 2 FAILED: tree(4) != expected\n"
              "Input GTML ---\n%.500s\n---\n"
              "Expected >>>\n%s\n>>>\n"
              "Got <<<\n%s\n<<<\n"
              "========== gtml =========\n%s\n",
              tests[i].lineno, tests[i].name,
              tests[i].input, tests[i].output, dump2,
              gtml);
      goto cleanup;
    }

    printf ("[%30s]: passed\n", tests[i].name);
  }

  ret = EXIT_SUCCESS;

cleanup:
  free (gtml);
  free (dump1);
  free (dump2);
  xtree_node_free (&parent1);
  xtree_node_free (&parent2);
  xtree_reader_free (&reader);
  if ((dumperr (&err)) != 0)
    ret = EXIT_FAILURE;
  xtree_errobj_reset (&err, 0);
  return ret;
}

/*
 * Helper: dump the full error context for a fuzz failure.
 *
 * Prints everything available at the point of failure, clearly labelled:
 *   - Full input (all bytes, non-printable escaped as \xNN)
 *   - Error object (if set)
 *   - tree(2): first parse result (dump1 if available, else live dump)
 *   - Dumped GTML from parse_dump (if available)
 *   - tree(4): re-parse result (dump2 if available, else live dump)
 */
static void fuzz_error (size_t iter, size_t niter,
                        const unsigned char *input, size_t input_len,
                        struct xtree_errobj_t *err,
                        const char *dump1, const char *gtml,
                        const char *dump2,
                        xtree_node_t *parent1, xtree_node_t *parent2)
{
  fflush (stdout);
  fprintf (stderr, "\n=== FUZZ FAILURE (iter %zu/%zu) ===\n", iter + 1, niter);

  /* Full input */
  fprintf (stderr, "\n--- input (%zu bytes) ---\n  ", input_len);
  for (size_t i = 0; i < input_len; i++) {
    unsigned char c = input[i];
    if (c >= 0x20 && c < 0x7f)
      fputc (c, stderr);
    else
      fprintf (stderr, "\\x%02x", c);
  }
  fprintf (stderr, "\n");

  /* Error object */
  if (err && (err->libcode || err->syscode)) {
    fprintf (stderr, "\n--- error object ---\n");
    xtree_errobj_dump (err, stderr);
  }

  /* tree(2): first parse */
  if (dump1) {
    fprintf (stderr, "\n--- tree(2): first parse ---\n%s\n", dump1);
  } else if (parent1) {
    char *d = xtree_node_dump_str (parent1, 0);
    if (d) {
      fprintf (stderr, "\n--- tree(2): first parse ---\n%s\n", d);
      free (d);
    } else {
      fprintf (stderr, "\n--- tree(2): first parse ---\n  (dump failed)\n");
    }
  }

  /* Dumped GTML */
  if (gtml) {
    fprintf (stderr, "\n--- dumped GTML (parse_dump output) ---\n  %s\n", gtml);
  }

  /* tree(4): re-parse */
  if (dump2) {
    fprintf (stderr, "\n--- tree(4): re-parse of dumped GTML ---\n%s\n", dump2);
  } else if (parent2) {
    char *d = xtree_node_dump_str (parent2, 0);
    if (d) {
      fprintf (stderr, "\n--- tree(4): re-parse of dumped GTML ---\n%s\n", d);
      free (d);
    } else {
      fprintf (stderr, "\n--- tree(4): re-parse of dumped GTML ---\n"
               "  (dump failed)\n");
    }
  }

  fprintf (stderr, "\n=== END FUZZ FAILURE ===\n\n");
}

/*
 * Fuzz test: generate semi-structured random byte sequences, feed them
 * to the parser, and verify that:
 *
 *   1. The parser does not crash or hang (any input is either accepted
 *      or rejected with an error — never a segfault or infinite loop).
 *   2. If the input is accepted, the roundtrip holds: dumping the tree
 *      and re-parsing produces the same tree.
 *
 * The RNG is seeded with a fixed value (42) so that failures are
 * reproducible. Adjust NITER to run more or fewer iterations.
 *
 * Note: \0 bytes are not generated, because xtree_reader_str() takes a
 * null-terminated C string. All other byte values (1-255) may appear.
 *
 * Output: on success (including expected rejections), prints only
 * "[name]: PASSED" matching the format of other tests.  On failure,
 * prints the full input, error object, and both trees to stderr.
 */
static int test_gtml_fuzz1 (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;
  // static const size_t NITER = 1000;
  static const size_t NITER = 1000 * 1000;
  static const size_t BUFSZ = 256;

  static const char *paddles = "-/|\\";
  size_t paddles_idx = 0;

  unsigned char buf[BUFSZ];
  // char name[21];       /* first 20 chars of input, non-printable -> '.' */
  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent1 = NULL;
  xtree_node_t *parent2 = NULL;
  char *dump1 = NULL;
  char *dump2 = NULL;
  char *gtml = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  /* Fixed seed for reproducibility */
  srand (42);

  printf ("Fuzzing ...\n");
  for (size_t iter = 0; iter < NITER; iter++) {
    /* --- Generate fuzz input --- */
    size_t len = 1 + (unsigned)((size_t)rand () % (BUFSZ - 1));
    for (size_t i = 0; i < len; i++) {
      int r = rand () % 100;
      if (r < 35) {
        static const char special[] =
            "<>\"'&;/\\!?#=-[] ]]>? \n\t\r=<";
        buf[i] = (unsigned char)special[(unsigned)((size_t)rand ()
            % (sizeof special - 1))];
      } else if (r < 75) {
        buf[i] = (unsigned char)(33 + (rand () % 94));
      } else {
        buf[i] = (unsigned char)(1 + (rand () % 255));
      }
    }
    buf[len] = '\0';

#if 0
    /* Build the 20-char test name from the first 20 bytes */
    size_t namelen = len < 20 ? len : 20;
    for (size_t i = 0; i < namelen; i++) {
      unsigned char c = buf[i];
      name[i] = (c >= 0x20 && c < 0x7f) ? (char)c : '.';
    }
    name[namelen] = '\0';
#endif

    /* --- Parse the fuzz input --- */
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("fuzz source", buf))) {
      PERROR ("iter %zu: Failed to create reader\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, NULL, NULL, NULL,
                  NULL, NULL);
      goto cleanup;
    }

    xtree_node_free (&parent1);
    if (!(parent1 = xtree_node_new (&err, NULL, U("#root"),
                                    xtree_node_type_LIST))) {
      PERROR ("iter %zu: Failed to create root node\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, NULL, NULL, NULL,
                  NULL, NULL);
      goto cleanup;
    }

    err.libcode = 0;
    err.syscode = 0;
    if (!(xtree_gtml_parse (&err, parent1, reader, MAX_DEPTH))) {
      /* Parse rejected the input — this is fine for fuzz data */
      printf ("\r[ %c ] %zu", paddles[paddles_idx++ % 4], iter); fflush (stdout);
      continue;
    }

    /* --- Parse succeeded: verify roundtrip --- */
    free (dump1);
    if (!(dump1 = xtree_node_dump_str (parent1, 0))) {
      PERROR ("iter %zu: Failed to dump tree(2)\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, NULL, NULL, NULL,
                  parent1, NULL);
      goto cleanup;
    }

    free (gtml);
    err.libcode = 0;
    err.syscode = 0;
    if (!(gtml = xtree_gtml_parse_dump (&err, parent1, 0))) {
      PERROR ("iter %zu: xtree_gtml_parse_dump failed\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, NULL, NULL,
                  parent1, NULL);
      goto cleanup;
    }

    /* Re-parse the dumped GTML */
    xtree_reader_free (&reader);
    if (!(reader = xtree_reader_str ("dumped gtml", U(gtml)))) {
      PERROR ("iter %zu: Failed to create reader for re-parse\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, gtml, NULL,
                  parent1, NULL);
      goto cleanup;
    }

    xtree_node_free (&parent2);
    if (!(parent2 = xtree_node_new (&err, NULL, U("#root"),
                                    xtree_node_type_LIST))) {
      PERROR ("iter %zu: Failed to create root for re-parse\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, gtml, NULL,
                  parent1, NULL);
      goto cleanup;
    }

    err.libcode = 0;
    err.syscode = 0;
    if (!(xtree_gtml_parse (&err, parent2, reader, MAX_DEPTH))) {
      PERROR ("iter %zu: Re-parse of dumped GTML FAILED\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, gtml, NULL,
                  parent1, parent2);
      goto cleanup;
    }

    free (dump2);
    if (!(dump2 = xtree_node_dump_str (parent2, 0))) {
      PERROR ("iter %zu: Failed to dump tree(4)\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, gtml, NULL,
                  parent1, parent2);
      goto cleanup;
    }

    if ((strcmp (dump1, dump2)) != 0) {
      PERROR ("iter %zu: ROUNDTRIP MISMATCH\n", iter + 1);
      fuzz_error (iter, NITER, buf, len, &err, dump1, gtml, dump2,
                  parent1, parent2);
      goto cleanup;
    }

    /* All checks passed */
    printf ("\r[ %c ] %zu", paddles[paddles_idx++ % 4], iter); fflush (stdout);
  }

  printf ("\n[%s]: all %zu iterations completed without crashes or "
          "mismatches\n",
          __func__, NITER);
  ret = EXIT_SUCCESS;

cleanup:
  free (gtml);
  free (dump1);
  free (dump2);
  xtree_node_free (&parent1);
  xtree_node_free (&parent2);
  xtree_reader_free (&reader);
  /* Note: do NOT call dumperr() here — expected parse failures set
     err.libcode for rejected fuzz input, which is normal behaviour
     and should not be treated as a test failure. */
  xtree_errobj_reset (&err, 0);
  return ret;
}

#if 0
// This test is conditionally enabled when the fuzz tester reports a problem.
// The input causing the problem is copied into this test, this test is
// repeatedly executed during edit/build/test cycles until the problem is fixed.
static int arb_test (void)
{
  int ret = EXIT_FAILURE;
  static const size_t MAX_DEPTH = 16;
  static const unsigned char *input = U("e/\xed\x0a\xca!]j&;<\x0a");

  xtree_reader_t *reader = NULL;
  struct xtree_errobj_t err = {};
  xtree_node_t *parent1 = NULL;
  xtree_node_t *parent2 = NULL;
  char *dump1 = NULL;
  char *dump2 = NULL;
  char *gtml = NULL;

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to init the error object\n");
    err.libcode = xtree_errcode_OOM;
    goto cleanup;
  }

  /* --- Step 1: Parse the input --- */
  if (!(reader = xtree_reader_str ("arb source", input))) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  if (!(parent1 = xtree_node_new (&err, NULL, U("#root"),
                                  xtree_node_type_LIST))) {
    PERROR ("Failed to create root node\n");
    goto cleanup;
  }

  if (!(xtree_gtml_parse (&err, parent1, reader, MAX_DEPTH))) {
    /* Input was rejected.  This is the correct behaviour: the input
     * contains &; (empty entity), which must be rejected per the
     * ecode-empty test in test_gtml_parse_fail. */
    printf ("[%s]: input correctly rejected (%s)\n",
            __func__,
            xtree_errcode_str (err.libcode));
    ret = EXIT_SUCCESS;
    goto cleanup;
  }

  /* Input was accepted — this is the bug.  &; (empty entity) should
   * have been rejected.  Roundtrip to demonstrate the inconsistency. */
  printf ("[%s]: input accepted (BUG: &; should be rejected)\n", __func__);

  /* --- Step 2: Dump tree(2) --- */
  if (!(dump1 = xtree_node_dump_str (parent1, 0))) {
    PERROR ("Failed to dump tree(2)\n");
    goto cleanup;
  }
  printf ("--- tree(2): first parse ---\n%s\n", dump1);

  /* --- Step 3: Dump tree(2) to GTML --- */
  err.libcode = 0;
  err.syscode = 0;
  if (!(gtml = xtree_gtml_parse_dump (&err, parent1, 0))) {
    PERROR ("xtree_gtml_parse_dump failed\n");
    xtree_errobj_dump (&err, stdout);
    goto cleanup;
  }
  printf ("--- dumped GTML ---\n%s\n\n", gtml);

  /* --- Step 4: Re-parse the dumped GTML --- */
  xtree_reader_free (&reader);
  if (!(reader = xtree_reader_str ("dumped gtml", U(gtml)))) {
    PERROR ("Failed to create reader for re-parse\n");
    goto cleanup;
  }

  if (!(parent2 = xtree_node_new (&err, NULL, U("#root"),
                                  xtree_node_type_LIST))) {
    PERROR ("Failed to create root for re-parse\n");
    goto cleanup;
  }

  err.libcode = 0;
  err.syscode = 0;
  if (!(xtree_gtml_parse (&err, parent2, reader, MAX_DEPTH))) {
    /* Re-parse rejected the dumped GTML.  This is correct (&; is
     * invalid), but it exposes the inconsistency: the first parse
     * accepted &; while the re-parse rejected it. */
    printf ("--- re-parse result ---\n");
    printf ("Re-parse correctly rejected &; with: %s\n",
            xtree_errcode_str (err.libcode));
    xtree_errobj_dump (&err, stdout);
    printf ("\n");
    printf ("BUG: first parse accepted &; (empty entity) but re-parse "
            "correctly rejected it.\n");
    printf ("The parser must reject &; in all contexts, not just when "
            "&; is the entire input (see ecode-empty test).\n");
    goto cleanup;
  }

  /* Both parses succeeded — compare trees */
  if (!(dump2 = xtree_node_dump_str (parent2, 0))) {
    PERROR ("Failed to dump tree(4)\n");
    goto cleanup;
  }

  if ((strcmp (dump1, dump2)) != 0) {
    printf ("--- ROUNDTRIP MISMATCH ---\n");
    printf ("  tree(2):\n%s\n", dump1);
    printf ("  tree(4):\n%s\n", dump2);
    goto cleanup;
  }

  /* Both parses accepted &; and produced the same tree.
   * Unexpected, but not a roundtrip failure. */
  printf ("[%s]: roundtrip OK (both parses accepted &;)\n", __func__);
  ret = EXIT_SUCCESS;

cleanup:
  free (gtml);
  free (dump1);
  free (dump2);
  xtree_node_free (&parent1);
  xtree_node_free (&parent2);
  xtree_reader_free (&reader);
  /* Do NOT call dumperr() — a rejected parse sets err.libcode which
   * is normal and should not be treated as a test failure. */
  xtree_errobj_reset (&err, 0);
  return ret;
} 
#endif


















int main (int argc, char **argv)
{
  int errcount = 0;
  size_t testcount = 0;
#define TEST(x)     { #x, false, x }

  static struct {
    const char *name;
    bool selected;
    int (*fptr) (void);
  } tests[] = {

#if 0
    TEST (arb_test),
#endif

    /* Tests for xtree_gtml_scan() */
    TEST (test_gtml_scan_happy),
    TEST (test_gtml_parse_happy),
    TEST (test_gtml_parse_edge),
    TEST (test_gtml_parse_fail),
    TEST (test_gtml_spec_accept),
    TEST (test_gtml_spec_reject),
    TEST (test_gtml_spec_gaps),
    TEST (test_gtml_roundtrip),
    TEST (test_gtml_fuzz1),
  };
#undef TEST

  static const size_t ntests = sizeof tests / sizeof tests[0];

  // Determine which tests should be selected for execution.
  for (size_t i=0; i<ntests; i++) {
    if (argc == 1) {
      tests[i].selected = true;
      continue;
    }
    if (argc > 1 && (strcmp (argv[1], "all") == 0)) {
      tests[i].selected = true;
      continue;
    }
    for (int j=1; j<argc; j++) {
      if ((strcmp (argv[j], tests[i].name) == 0)) {
        tests[i].selected = true;
      } else {
      }
    }
  }

  printf ("testing xtree_gtml library\n");
  for (size_t i=0; i<ntests; i++) {
    if (tests[i].selected) {
      fflush (stdout);
      int rc = tests[i].fptr ();
      printf (
              "+------------------------------------------------------------+\n"
              "| %30s: %s%20s |\n"
              "+------------------------------------------------------------+\n",
              tests[i].name, rc ? "FAILED" : "PASSED", " ");
      errcount += rc ? 1 : 0;
      testcount++;
    }
  }
  if (errcount) {
    printf ("FAILED: %i/%zu tests failed\n", errcount, testcount);
  } else {
    printf ("PASSED: All %zu tests passed\n", testcount);
  }
  return errcount;
}
