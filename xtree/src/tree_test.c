#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>


#include <unistd.h>


/* Small test program to test the xtree library */
#include "ds_str.h"
#include "xtree_err.h"
#include "xtree.h"
#include "xtree_reader.h"


/* All xtree text (names, values, attribute keys, input) is unsigned char *
 * so that UTF-8 survives. U() gives a string literal (or char buffer) that
 * type; the u* helpers are the unsigned char * equivalents of the string.h
 * functions the tests need. */
#define U(s)    ((const unsigned char *)(s))
#define CS(s)   ((const char *)(s))   /* for printf-style %s only */

static int ustrcmp (const unsigned char *a, const unsigned char *b)
{
  return strcmp ((const char *)a, (const char *)b);
}

#define PERROR(...)   do { \
  fprintf (stderr, "%s:%i ", __FILE__, __LINE__); \
  fprintf (stderr, __VA_ARGS__); \
} while (0)

static void dumperr (struct xtree_errobj_t *err)
{
  if (err->libcode || err->syscode) {
    xtree_errobj_dump (err, stdout);
  }
}

/* Read an entire file into a single heap-allocated NUL-terminated
 * string. Caller must free the returned buffer. Returns NULL on
 * error. */
static char *fslurp (const char *fname)
{
  if (!fname)
    return NULL;

  FILE *f = fopen (fname, "rb");
  if (!f)
    return NULL;

  if (fseek (f, 0, SEEK_END) != 0) {
    fclose (f);
    return NULL;
  }

  long len = ftell (f);
  if (len < 0) {
    fclose (f);
    return NULL;
  }
  rewind (f);

  char *buf = malloc ((size_t)len + 1);
  if (!buf) {
    fclose (f);
    return NULL;
  }

  size_t got = fread (buf, 1, (size_t)len, f);
  fclose (f);

  if (got != (size_t)len) {
    free (buf);
    return NULL;
  }

  buf[(size_t)len] = '\0';
  return buf;
}

/* Create a temporary file under /tmp. On success *dst_fname is set to a
 * heap-allocated filename (caller must free) and *dst_outf to an open
 * FILE* (caller must fclose). Returns true on success, false on
 * error. */
static bool fdump (char **dst_fname, FILE **dst_outf)
{
  if (!dst_fname || !dst_outf)
    return false;

  *dst_fname = NULL;
  *dst_outf = NULL;

  char tmpl[] = "/tmp/xtree_dump_XXXXXX";
  int fd = mkstemp (tmpl);
  if (fd < 0)
    return false;

  FILE *outf = fdopen (fd, "w+");
  if (!outf) {
    close (fd);
    remove (tmpl);
    return false;
  }

  char *fname = ds_str_dup (tmpl);
  if (!fname) {
    fclose (outf);
    remove (tmpl);
    return false;
  }

  *dst_fname = fname;
  *dst_outf = outf;
  return true;
}

static int basic_test (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *rootnode = xtree_node_new (&err, NULL, U ("rootnode"), xtree_node_type_LIST);
  xtree_node_t *tmpnode = NULL;

  if (!rootnode) {
    PERROR ("Failed to create root node\n");
    goto cleanup;
  }

  if (!(xtree_node_attr_new (&err, rootnode, U ("n1"), U ("v1")))) {
    PERROR ("Failed to add first attrs to rootnode\n");
    goto cleanup;
  }

  if (!(xtree_node_attr_name_value_set (&err, rootnode, U ("n1"), U ("v-two")))) {
    PERROR ("Failed to reset the name of the attribute\n");
    goto cleanup;
  }

  const unsigned char *tmp = NULL;
  if (!(tmp = xtree_node_attr_name_value_get1 (&err, rootnode, U ("n1")))) {
    PERROR ("Failed to retrieve the node attribute value\n");
    goto cleanup;
  }
  if ((ustrcmp (tmp, U ("v-two"))) != 0) {
    PERROR ("[%s]: Expected attribute to be [%s]\n", tmp, "v-two");
    goto cleanup;
  }

  for (size_t i=0; i<4; i++) {
    char nname[20];
    char nvalue[20];
    snprintf (nname, sizeof nname, "name-%zu", i);
    snprintf (nvalue, sizeof nvalue, "value-%zu", i);
    enum xtree_node_type_t type =
      (!(i % 2))
        ? xtree_node_type_ATOM
        : xtree_node_type_LIST;

    if (!(tmpnode = xtree_node_new (&err, rootnode, U (nname), type))) {
      PERROR ("Failed to create childnode %zu\n", i);
      goto cleanup;
    }
    const unsigned char *set = NULL;
    switch (type) {
      case xtree_node_type_ATOM:
        set = xtree_node_value_set (&err, tmpnode, U (nvalue));
        break;
      case xtree_node_type_LIST:
        set = xtree_node_attr_new (&err, tmpnode, U ("_tag"),  U (nname));
        break;
      case xtree_node_type_UNKNOWN:
      default:
        PERROR ("[%i]: Node type is not recognised\n", type);
        set = NULL;
        break;
    }
    if (!set) {
      PERROR ("Failed to set value or attribute");
      goto cleanup;
    }
  }

  ret = EXIT_SUCCESS;
cleanup:
  xtree_node_free (&tmpnode);
  xtree_node_free (&rootnode);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_create_root_list_node
static int test_create_root_list_node (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create root LIST node\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_create_root_atom_node
static int test_create_root_atom_node (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("atom_root"), xtree_node_type_ATOM);
  if (!node) {
    PERROR("Failed to create root ATOM node\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_free_null_safety
static int test_node_free_null_safety (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("test"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  // Test standard free
  xtree_node_free (&node);

  // Test freeing NULL pointer (should not crash)
  xtree_node_free (&node);
  xtree_node_free (NULL);

  ret = EXIT_SUCCESS;

cleanup:
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_atom_value_set_get
static int test_atom_value_set_get (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("atom"), xtree_node_type_ATOM);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *val_in = U ("Hello World");
  const unsigned char *set_res = xtree_node_value_set (&err, node, val_in);
  if (!set_res) {
    PERROR("Failed to set value\n");
    goto cleanup;
  }

  if (ustrcmp (set_res, val_in) != 0) {
    PERROR("Set return value mismatch\n");
    goto cleanup;
  }

  const unsigned char *val_out = xtree_node_value_get (&err, node);
  if (!val_out || ustrcmp (val_out, val_in) != 0) {
    PERROR("Get value mismatch or NULL\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_atom_value_on_list
static int test_atom_value_on_list (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("list"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *res = xtree_node_value_set (&err, node, U ("Should not work?"));
  if (res != NULL) {
    PERROR("Warning: Value set on LIST node returned success.\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attribute_add_get
static int test_attribute_add_get (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *key = U ("lang");
  const unsigned char *val = U ("C");

  if (!xtree_node_attr_new (&err, node, key, val)) {
    PERROR("Failed to add attribute\n");
    goto cleanup;
  }

  const unsigned char *retrieved = xtree_node_attr_name_value_get1 (&err, node, key);
  if (!retrieved || ustrcmp (retrieved, val) != 0) {
    PERROR("Failed to retrieve attribute or mismatch\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attribute_update
static int test_attribute_update (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *key = U ("id");
  xtree_node_attr_new (&err, node, key, U ("100"));

  const unsigned char *new_val = U ("200");
  const unsigned char *res = xtree_node_attr_name_value_set (&err, node, key, new_val);

  if (!res || ustrcmp (res, new_val) != 0) {
    PERROR("Failed to update attribute\n");
    goto cleanup;
  }

  const unsigned char *check = xtree_node_attr_name_value_get1 (&err, node, key);
  if (!check) {
    PERROR ("Attribute retrieval returned NULL\n");
    goto cleanup;
  }
  if (ustrcmp (check, new_val) != 0) {
    PERROR("Attribute value not actually updated\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attribute_update_nonexistent
static int test_attribute_update_nonexistent (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *res = xtree_node_attr_name_value_set (&err, node, U ("nonexistent"), U ("val"));
  if (res != NULL) {
    PERROR("Setting nonexistent attribute should return NULL per spec\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attribute_duplicate_names
static int test_attribute_duplicate_names (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *key = U ("color");
  xtree_node_attr_new (&err, node, key, U ("red"));
  xtree_node_attr_new (&err, node, key, U ("blue"));

  const unsigned char *res = xtree_node_attr_name_value_get1 (&err, node, key);
  if (!res || ustrcmp (res, U ("red")) != 0) {
    PERROR("get1 did not return the first attribute\n");
    goto cleanup;
  }

  xtree_node_attr_name_value_set (&err, node, key, U ("green"));
  res = xtree_node_attr_name_value_get1 (&err, node, key);
  if (!res || ustrcmp (res, U ("green")) != 0) {
    PERROR("Updating did not update the first attribute\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_append
static int test_child_append (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *children[5];
  for (int i = 0; i < 5; i++) {
    children[i] = xtree_node_new (&err, root, U ("child"), xtree_node_type_ATOM);
    if (!children[i]) {
      PERROR("Failed to create child %d\n", i);
      goto cleanup;
    }
  }

  size_t count = xtree_node_child_count (root);
  if (count != 5) {
    PERROR("Expected 5 children, got %zu\n", count);
    goto cleanup;
  }

  for (size_t i = 0; i < 5; i++) {
    if (xtree_node_child_get (&err, root, i) != children[i]) {
      PERROR("Child at position %zu does not match appended child\n", i);
      goto cleanup;
    }
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_detach_middle
static int test_child_detach_middle (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *c1 = xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM);
  xtree_node_t *c2 = xtree_node_new (&err, root, U ("c2"), xtree_node_type_ATOM);
  xtree_node_t *c3 = xtree_node_new (&err, root, U ("c3"), xtree_node_type_ATOM);

  if (!c1 || !c2 || !c3) {
    PERROR("Failed to create children\n");
    goto cleanup;
  }

  (void)c1; // Used for setup only
  (void)c3; // Used for setup only


  xtree_node_t *detached = xtree_node_child_detach (&err, root, 1);
  if (!detached) {
    PERROR("Failed to detach child\n");
    goto cleanup;
  }

  if (detached != c2) {
    PERROR("Detached node pointer mismatch\n");
    goto cleanup;
  }

  xtree_node_free (&detached);
  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_detach_bounds
static int test_child_detach_bounds (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  if (!xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM)) {
      PERROR("Failed to create child\n");
      goto cleanup;
  }

  xtree_node_t *detached = xtree_node_child_detach (&err, root, 10);
  if (detached != NULL) {
    PERROR("Detaching out of bounds should return NULL\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_insert_at_position
static int test_child_insert_at_position (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *c1 = xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM);
  xtree_node_t *c3 = xtree_node_new (&err, root, U ("c3"), xtree_node_type_ATOM);

  if (!c1 || !c3) goto cleanup;

  xtree_node_t *c2 = xtree_node_new (&err, NULL, U ("c2"), xtree_node_type_ATOM);
  if (!c2) goto cleanup;

  xtree_node_t *res = xtree_node_child_attach (&err, root, c2, 1);
  if (!res) {
    PERROR("Failed to attach child at position\n");
    goto cleanup;
  }

  size_t count = xtree_node_child_count (root);
  if (count != 3) {
    PERROR("Expected 3 children, got %zu\n", count);
    goto cleanup;
  }

  if (xtree_node_child_get (&err, root, 0) != c1) {
    PERROR("Position 0 should be c1\n");
    goto cleanup;
  }
  if (xtree_node_child_get (&err, root, 1) != c2) {
    PERROR("Position 1 should be c2 (inserted)\n");
    goto cleanup;
  }
  if (xtree_node_child_get (&err, root, 2) != c3) {
    PERROR("Position 2 should be c3\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_attach_bounds_append
static int test_child_attach_bounds_append (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *c1 = xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM);
  if (!c1) {
    PERROR("Failed to create c1\n");
    goto cleanup;
  }

  xtree_node_t *c_new = xtree_node_new (&err, NULL, U ("c_new"), xtree_node_type_ATOM);
  if (!c_new) goto cleanup;

  xtree_node_t *res = xtree_node_child_attach (&err, root, c_new, 100);
  if (!res) {
    PERROR("Failed to attach child at out of bounds position\n");
    goto cleanup;
  }

  size_t count = xtree_node_child_count (root);
  if (count != 2) {
    PERROR("Expected 2 children, got %zu\n", count);
    goto cleanup;
  }

  if (xtree_node_child_get (&err, root, 0) != c1) {
    PERROR("Position 0 should be c1\n");
    goto cleanup;
  }
  if (xtree_node_child_get (&err, root, 1) != c_new) {
    PERROR("Position 1 should be c_new (appended)\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_reparenting
static int test_node_reparenting (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *parent_a = xtree_node_new (&err, NULL, U ("parent_a"), xtree_node_type_LIST);
  xtree_node_t *parent_b = xtree_node_new (&err, NULL, U ("parent_b"), xtree_node_type_LIST);

  if (!parent_a || !parent_b) goto cleanup;

  xtree_node_t *child = xtree_node_new (&err, parent_a, U ("child"), xtree_node_type_ATOM);
  if (!child) goto cleanup;

  if (xtree_node_child_count (parent_a) != 1) {
    PERROR("parent_a should start with 1 child\n");
    goto cleanup;
  }
  if (xtree_node_child_count (parent_b) != 0) {
    PERROR("parent_b should start with 0 children\n");
    goto cleanup;
  }

  xtree_node_t *res = xtree_node_child_attach (&err, parent_b, child, 0);
  if (!res) {
    PERROR("Failed to reparent node\n");
    goto cleanup;
  }

  if (xtree_node_child_count (parent_a) != 0) {
    PERROR("parent_a should have 0 children after reparenting, got %zu\n",
           xtree_node_child_count (parent_a));
    goto cleanup;
  }
  if (xtree_node_child_count (parent_b) != 1) {
    PERROR("parent_b should have 1 child after reparenting\n");
    goto cleanup;
  }
  if (xtree_node_child_get (&err, parent_b, 0) != child) {
    PERROR("parent_b's child should be the reparented node\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&parent_a);
  xtree_node_free (&parent_b);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_type_string
static int test_node_type_string (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  const char *s_unknown = xtree_node_type_string (xtree_node_type_UNKNOWN);
  const char *s_atom    = xtree_node_type_string (xtree_node_type_ATOM);
  const char *s_list    = xtree_node_type_string (xtree_node_type_LIST);

  if (!s_unknown || !s_atom || !s_list) {
    PERROR("xtree_node_type_string returned NULL for a known type\n");
    goto cleanup;
  }

  if (strcmp (s_unknown, "xtree_node_type_UNKNOWN") != 0) {
    PERROR("Expected UNKNOWN, got [%s]\n", s_unknown);
    goto cleanup;
  }
  if (strcmp (s_atom, "xtree_node_type_ATOM") != 0) {
    PERROR("Expected ATOM, got [%s]\n", s_atom);
    goto cleanup;
  }
  if (strcmp (s_list, "xtree_node_type_LIST") != 0) {
    PERROR("Expected LIST, got [%s]\n", s_list);
    goto cleanup;
  }

  // Out of range value should not crash
  const char *s_bogus = xtree_node_type_string ((enum xtree_node_type_t)999);
  if (!s_bogus) {
    PERROR("xtree_node_type_string returned NULL for out-of-range value\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_name_get_set
static int test_node_name_get_set (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("initial"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  const unsigned char *name = xtree_node_name_get (node);
  if (!name || ustrcmp (name, U ("initial")) != 0) {
    PERROR("Expected initial name, got [%s]\n", name ? CS (name) : "(null)");
    goto cleanup;
  }

  const unsigned char *set_res = xtree_node_name_set (&err, node, U ("changed"));
  if (!set_res || ustrcmp (set_res, U ("changed")) != 0) {
    PERROR("Failed to set node name\n");
    goto cleanup;
  }

  name = xtree_node_name_get (node);
  if (!name || ustrcmp (name, U ("changed")) != 0) {
    PERROR("Name was not actually updated, got [%s]\n", name ? CS (name) : "(null)");
    goto cleanup;
  }

  // Setting NULL should default to ""
  set_res = xtree_node_name_set (&err, node, NULL);
  if (!set_res) {
    PERROR("Setting name to NULL failed\n");
    goto cleanup;
  }
  name = xtree_node_name_get (node);
  if (!name || ustrcmp (name, U ("")) != 0) {
    PERROR("Expected empty string after NULL name set, got [%s]\n",
           name ? CS (name) : "(null)");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_name_optional
static int test_node_name_optional (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, NULL, xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node with NULL name\n");
    goto cleanup;
  }

  const unsigned char *name = xtree_node_name_get (node);
  if (!name) {
    PERROR("Name should default to non-NULL (\"\")\n");
    goto cleanup;
  }
  if (ustrcmp (name, U ("")) != 0) {
    PERROR("Expected default name to be \"\", got [%s]\n", name);
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_type_get
static int test_node_type_get (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *atom = xtree_node_new (&err, NULL, U ("a"), xtree_node_type_ATOM);
  xtree_node_t *list = xtree_node_new (&err, NULL, U ("l"), xtree_node_type_LIST);

  if (!atom || !list) {
    PERROR("Failed to create nodes\n");
    goto cleanup;
  }

  if (xtree_node_type_get (atom) != xtree_node_type_ATOM) {
    PERROR("Expected ATOM type\n");
    goto cleanup;
  }
  if (xtree_node_type_get (list) != xtree_node_type_LIST) {
    PERROR("Expected LIST type\n");
    goto cleanup;
  }

  // NULL should return UNKNOWN
  if (xtree_node_type_get (NULL) != xtree_node_type_UNKNOWN) {
    PERROR("Expected UNKNOWN for NULL node\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&atom);
  xtree_node_free (&list);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_type_get_invalid_create
static int test_node_type_get_invalid_create (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  // Only ATOM and LIST are allowable per the header docs
  xtree_node_t *bad = xtree_node_new (&err, NULL, U ("bad"), xtree_node_type_UNKNOWN);
  if (bad != NULL) {
    PERROR("Creating node with UNKNOWN type should return NULL\n");
    xtree_node_free (&bad);
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_parent
static int test_node_parent (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  // A root node should have no parent
  if (xtree_node_parent (&err, root) != NULL) {
    PERROR("Root node should have NULL parent\n");
    goto cleanup;
  }

  xtree_node_t *child = xtree_node_new (&err, root, U ("child"), xtree_node_type_ATOM);
  if (!child) {
    PERROR("Failed to create child\n");
    goto cleanup;
  }

  if (xtree_node_parent (&err, child) != root) {
    PERROR("Child's parent should be root\n");
    goto cleanup;
  }

  // After detaching, parent should become NULL
  xtree_node_t *detached = xtree_node_child_detach (&err, root, 0);
  if (!detached) {
    PERROR("Failed to detach child\n");
    goto cleanup;
  }

  if (xtree_node_parent (&err, detached) != NULL) {
    PERROR("Detached node should have NULL parent\n");
    xtree_node_free (&detached);
    goto cleanup;
  }

  xtree_node_free (&detached);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_value_append
static int test_value_append (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("atom"), xtree_node_type_ATOM);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  if (!xtree_node_value_set (&err, node, U ("Hello"))) {
    PERROR("Failed to set initial value\n");
    goto cleanup;
  }

  const unsigned char *appended = xtree_node_value_append (&err, node, U (" World"));
  if (!appended) {
    PERROR("Failed to append to value\n");
    goto cleanup;
  }
  if (ustrcmp (appended, U ("Hello World")) != 0) {
    PERROR("Expected [Hello World], got [%s]\n", appended);
    goto cleanup;
  }

  const unsigned char *check = xtree_node_value_get (&err, node);
  if (!check || ustrcmp (check, U ("Hello World")) != 0) {
    PERROR("Value get after append mismatch, got [%s]\n",
           check ? CS (check) : "(null)");
    goto cleanup;
  }

  // Append to a LIST node must fail
  xtree_node_t *list = xtree_node_new (&err, NULL, U ("list"), xtree_node_type_LIST);
  if (!list) {
    PERROR("Failed to create list node\n");
    goto cleanup;
  }
  xtree_errobj_reset (&err, 1024);
  const unsigned char *bad = xtree_node_value_append (&err, list, U ("nope"));
  if (bad != NULL) {
    PERROR("Append on LIST node should return NULL\n");
    xtree_node_free (&list);
    goto cleanup;
  }
  xtree_node_free (&list);

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_find
static int test_child_find (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *c0 = xtree_node_new (&err, root, U ("c0"), xtree_node_type_ATOM);
  xtree_node_t *c1 = xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM);
  xtree_node_t *c2 = xtree_node_new (&err, root, U ("c2"), xtree_node_type_ATOM);

  if (!c0 || !c1 || !c2) {
    PERROR("Failed to create children\n");
    goto cleanup;
  }

  if (xtree_node_child_find (&err, root, c0) != 0) {
    PERROR("c0 should be at position 0\n");
    goto cleanup;
  }
  if (xtree_node_child_find (&err, root, c1) != 1) {
    PERROR("c1 should be at position 1\n");
    goto cleanup;
  }
  if (xtree_node_child_find (&err, root, c2) != 2) {
    PERROR("c2 should be at position 2\n");
    goto cleanup;
  }

  // A node not in the tree should return (size_t)-1
  xtree_node_t *stranger = xtree_node_new (&err, NULL, U ("stranger"), xtree_node_type_ATOM);
  if (!stranger) {
    PERROR("Failed to create stranger node\n");
    goto cleanup;
  }
  size_t pos = xtree_node_child_find (&err, root, stranger);
  if (pos != (size_t)-1) {
    PERROR("Stranger should not be found, got %zu\n", pos);
    xtree_node_free (&stranger);
    goto cleanup;
  }
  xtree_node_free (&stranger);

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_append_api
static int test_child_append_api (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *a = xtree_node_new (&err, NULL, U ("a"), xtree_node_type_ATOM);
  xtree_node_t *b = xtree_node_new (&err, NULL, U ("b"), xtree_node_type_ATOM);
  if (!a || !b) {
    PERROR("Failed to create standalone children\n");
    goto cleanup;
  }

  xtree_node_t *res = xtree_node_child_append (&err, root, a);
  if (res != a) {
    PERROR("child_append should return the appended child\n");
    goto cleanup;
  }
  res = xtree_node_child_append (&err, root, b);
  if (res != b) {
    PERROR("child_append should return the appended child\n");
    goto cleanup;
  }

  if (xtree_node_child_count (root) != 2) {
    PERROR("Expected 2 children after append, got %zu\n",
           xtree_node_child_count (root));
    goto cleanup;
  }
  if (xtree_node_child_get (&err, root, 0) != a) {
    PERROR("First appended child mismatch\n");
    goto cleanup;
  }
  if (xtree_node_child_get (&err, root, 1) != b) {
    PERROR("Second appended child mismatch\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_append_invalid
static int test_child_append_invalid (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  // Appending NULL should fail
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_child_append (&err, root, NULL) != NULL) {
    PERROR("Appending NULL child should return NULL\n");
    goto cleanup;
  }

  // Appending to a NULL parent should fail
  xtree_node_t *orphan = xtree_node_new (&err, NULL, U ("orphan"), xtree_node_type_ATOM);
  if (!orphan) {
    PERROR("Failed to create orphan\n");
    goto cleanup;
  }
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_child_append (&err, NULL, orphan) != NULL) {
    PERROR("Appending to NULL parent should return NULL\n");
    xtree_node_free (&orphan);
    goto cleanup;
  }
  xtree_node_free (&orphan);

  // Appending to an ATOM parent should fail
  xtree_node_t *atom_parent = xtree_node_new (&err, NULL, U ("ap"), xtree_node_type_ATOM);
  xtree_node_t *child = xtree_node_new (&err, NULL, U ("c"), xtree_node_type_ATOM);
  if (!atom_parent || !child) {
    PERROR("Failed to create atom parent / child\n");
    xtree_node_free (&atom_parent);
    xtree_node_free (&child);
    goto cleanup;
  }
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_child_append (&err, atom_parent, child) != NULL) {
    PERROR("Appending to ATOM parent should return NULL\n");
    xtree_node_free (&atom_parent);
    xtree_node_free (&child);
    goto cleanup;
  }
  xtree_node_free (&atom_parent);
  xtree_node_free (&child);

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attr_count
static int test_attr_count (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  if (xtree_node_attr_count (node) != 0) {
    PERROR("Fresh node should have 0 attributes\n");
    goto cleanup;
  }

  xtree_node_attr_new (&err, node, U ("a"), U ("1"));
  xtree_node_attr_new (&err, node, U ("b"), U ("2"));
  xtree_node_attr_new (&err, node, U ("a"), U ("3")); // duplicate name

  if (xtree_node_attr_count (node) != 3) {
    PERROR("Expected 3 attributes, got %zu\n", xtree_node_attr_count (node));
    goto cleanup;
  }

  // NULL node should return 0
  if (xtree_node_attr_count (NULL) != 0) {
    PERROR("NULL node should return 0 attributes\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attr_value_get_named_ordinal
static int test_attr_value_get_named_ordinal (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  xtree_node_attr_new (&err, node, U ("color"), U ("red"));
  xtree_node_attr_new (&err, node, U ("size"),  U ("large"));
  xtree_node_attr_new (&err, node, U ("color"), U ("blue")); // duplicate name

  // The ordinal counts only attributes of the specified name: the 0th
  // "color" is "red", the 1st is "blue", and the duplicate "color"s do
  // not shift the 0th "size".
  const unsigned char *c0 = xtree_node_attr_name_value_get (&err, node, U ("color"), 0);
  const unsigned char *c1 = xtree_node_attr_name_value_get (&err, node, U ("color"), 1);
  const unsigned char *s0 = xtree_node_attr_name_value_get (&err, node, U ("size"), 0);

  if (!c0 || ustrcmp (c0, U ("red")) != 0) {
    PERROR("0th [color] expected [red], got [%s]\n", c0 ? CS (c0) : "(null)");
    goto cleanup;
  }
  if (!c1 || ustrcmp (c1, U ("blue")) != 0) {
    PERROR("1st [color] expected [blue], got [%s]\n", c1 ? CS (c1) : "(null)");
    goto cleanup;
  }
  if (!s0 || ustrcmp (s0, U ("large")) != 0) {
    PERROR("0th [size] expected [large], got [%s]\n", s0 ? CS (s0) : "(null)");
    goto cleanup;
  }

  // Requesting the 2nd "color" when only two exist is out of bounds and
  // must return NULL with the error object set.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_name_value_get (&err, node, U ("color"), 2) != NULL) {
    PERROR("Out-of-range ordinal should return NULL\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("Out-of-range ordinal should set the error object\n");
    goto cleanup;
  }

  // An unknown name must also fail.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_name_value_get (&err, node, U ("nonexistent"), 0) != NULL) {
    PERROR("Unknown attribute name should return NULL\n");
    goto cleanup;
  }

  // Neither node nor name may be NULL.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_name_value_get (&err, NULL, U ("color"), 0) != NULL) {
    PERROR("NULL node should return NULL\n");
    goto cleanup;
  }
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_name_value_get (&err, node, NULL, 0) != NULL) {
    PERROR("NULL name should return NULL\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attr_duplicate_names_get1_vs_ordinal
static int test_attr_duplicate_names_get1_vs_ordinal (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  xtree_node_attr_new (&err, node, U ("k"), U ("v1"));
  xtree_node_attr_new (&err, node, U ("k"), U ("v2"));
  xtree_node_attr_new (&err, node, U ("k"), U ("v3"));

  // get1 returns the first match
  const unsigned char *first = xtree_node_attr_name_value_get1 (&err, node, U ("k"));
  if (!first || ustrcmp (first, U ("v1")) != 0) {
    PERROR("get1 expected [v1], got [%s]\n", first ? CS (first) : "(null)");
    goto cleanup;
  }

  // The ordinal get should expose all three in insertion order
  const unsigned char *i0 = xtree_node_attr_name_value_get (&err, node, U ("k"), 0);
  const unsigned char *i1 = xtree_node_attr_name_value_get (&err, node, U ("k"), 1);
  const unsigned char *i2 = xtree_node_attr_name_value_get (&err, node, U ("k"), 2);
  if (!i0 || ustrcmp (i0, U ("v1")) != 0 ||
      !i1 || ustrcmp (i1, U ("v2")) != 0 ||
      !i2 || ustrcmp (i2, U ("v3")) != 0) {
    PERROR("Ordinal duplicate attribute mismatch\n");
    goto cleanup;
  }

  // attr_count should reflect all three
  if (xtree_node_attr_count (node) != 3) {
    PERROR("Expected 3 attributes, got %zu\n", xtree_node_attr_count (node));
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_parent_after_attach
static int test_parent_after_attach (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *parent_a = xtree_node_new (&err, NULL, U ("a"), xtree_node_type_LIST);
  xtree_node_t *parent_b = xtree_node_new (&err, NULL, U ("b"), xtree_node_type_LIST);
  if (!parent_a || !parent_b) goto cleanup;

  xtree_node_t *child = xtree_node_new (&err, parent_a, U ("c"), xtree_node_type_ATOM);
  if (!child) goto cleanup;

  if (xtree_node_parent (&err, child) != parent_a) {
    PERROR("Child should report parent_a\n");
    goto cleanup;
  }

  if (xtree_node_child_attach (&err, parent_b, child, 0) != child) {
    PERROR("Failed to reparent child\n");
    goto cleanup;
  }

  if (xtree_node_parent (&err, child) != parent_b) {
    PERROR("Child should report parent_b after reparenting\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&parent_a);
  xtree_node_free (&parent_b);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_attr_new_null_params
static int test_attr_new_null_params (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("node"), xtree_node_type_LIST);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_new (&err, NULL, U ("k"), U ("v")) != NULL) {
    PERROR("attr_new with NULL node should return NULL\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("attr_new with NULL node should set the error object\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_new (&err, node, NULL, U ("v")) != NULL) {
    PERROR("attr_new with NULL name should return NULL\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("attr_new with NULL name should set the error object\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 1024);
  if (xtree_node_attr_new (&err, node, U ("k"), NULL) != NULL) {
    PERROR("attr_new with NULL value should return NULL\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("attr_new with NULL value should set the error object\n");
    goto cleanup;
  }

  // Failed calls must not have added anything.
  if (xtree_node_attr_count (node) != 0) {
    PERROR("Failed attr_new calls must not add attributes\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_new_invalid_parent_and_type
static int test_node_new_invalid_parent_and_type (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  // The parent must be of type _LIST.
  xtree_node_t *atom = xtree_node_new (&err, NULL, U ("atom"), xtree_node_type_ATOM);
  if (!atom) {
    PERROR("Failed to create atom node\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 1024);
  xtree_node_t *child = xtree_node_new (&err, atom, U ("child"), xtree_node_type_ATOM);
  if (child != NULL) {
    PERROR("Creating a child under an ATOM parent should return NULL\n");
    xtree_node_free (&child);
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("Creating a child under an ATOM parent should set the error object\n");
    goto cleanup;
  }

  // Only _ATOM and _LIST are allowable; out-of-range types must error too.
  xtree_errobj_reset (&err, 1024);
  xtree_node_t *bad = xtree_node_new (&err, NULL, U ("bad"),
                                      (enum xtree_node_type_t)999);
  if (bad != NULL) {
    PERROR("Creating a node with an out-of-range type should return NULL\n");
    xtree_node_free (&bad);
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("Out-of-range node type should set the error object\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 1024);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&atom);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_value_append_no_existing
static int test_value_append_no_existing (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *node = xtree_node_new (&err, NULL, U ("atom"), xtree_node_type_ATOM);
  if (!node) {
    PERROR("Failed to create node\n");
    goto cleanup;
  }

  // With no existing value, the appended string becomes the value.
  const unsigned char *val = xtree_node_value_append (&err, node, U ("first"));
  if (!val || ustrcmp (val, U ("first")) != 0) {
    PERROR("Expected [first], got [%s]\n", val ? CS (val) : "(null)");
    goto cleanup;
  }
  const unsigned char *check = xtree_node_value_get (&err, node);
  if (!check || ustrcmp (check, U ("first")) != 0) {
    PERROR("Value get after append mismatch, got [%s]\n",
           check ? CS (check) : "(null)");
    goto cleanup;
  }

  // And appending again concatenates onto it.
  val = xtree_node_value_append (&err, node, U (" second"));
  if (!val || ustrcmp (val, U ("first second")) != 0) {
    PERROR("Expected [first second], got [%s]\n", val ? CS (val) : "(null)");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&node);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_free_detaches_from_parent
static int test_free_detaches_from_parent (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  xtree_node_t *child = xtree_node_new (&err, root, U ("child"), xtree_node_type_ATOM);
  if (!child) {
    PERROR("Failed to create child\n");
    goto cleanup;
  }
  if (xtree_node_child_count (root) != 1) {
    PERROR("Expected 1 child before free\n");
    goto cleanup;
  }

  // Freeing an attached node must remove it from its parent.
  xtree_node_free (&child);
  if (xtree_node_child_count (root) != 0) {
    PERROR("Freed child was not detached from parent\n");
    goto cleanup;
  }

  // The header now documents that children are recursively freed, so
  // freeing a root with a subtree must be safe and complete.
  xtree_node_t *mid = xtree_node_new (&err, root, U ("mid"), xtree_node_type_LIST);
  if (!mid) {
    PERROR("Failed to create mid node\n");
    goto cleanup;
  }
  if (!xtree_node_new (&err, mid, U ("leaf"), xtree_node_type_ATOM)) {
    PERROR("Failed to create leaf node\n");
    goto cleanup;
  }
  xtree_node_free (&root); // recursively frees mid and leaf
  if (root != NULL) {
    PERROR("xtree_node_free should set the pointer to NULL\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root); // NULL-safe, may already be NULL
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_count_and_get_invalid
static int test_child_count_and_get_invalid (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *atom = xtree_node_new (&err, NULL, U ("atom"), xtree_node_type_ATOM);
  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!atom || !root) {
    PERROR("Failed to create nodes\n");
    goto cleanup;
  }

  // child_count: NULL or non-LIST node yields .
  if (xtree_node_child_count (NULL) != 0) {
    PERROR("NULL node should have 0 children\n");
    goto cleanup;
  }
  if (xtree_node_child_count (atom) != 0) {
    PERROR("ATOM node should have 0 children\n");
    goto cleanup;
  }

  if (!xtree_node_new (&err, root, U ("c1"), xtree_node_type_ATOM)) {
    PERROR("Failed to create child\n");
    goto cleanup;
  }

  // child_get out of bounds must fail and set the error object.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_child_get (&err, root, 5) != NULL) {
    PERROR("Out-of-bounds child_get should return NULL\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("Out-of-bounds child_get should set the error object\n");
    goto cleanup;
  }

  // A non-LIST node has no children to get.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_child_get (&err, atom, 0) != NULL) {
    PERROR("child_get on an ATOM node should return NULL\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&atom);
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_parent_err_only_on_error
static int test_parent_err_only_on_error (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) goto cleanup;

  // A root node has a NULL parent, but that is NOT an error: per the
  // header the error object is only set on error.
  if (xtree_node_parent (&err, root) != NULL) {
    PERROR("Root node should have NULL parent\n");
    goto cleanup;
  }
  if (err.libcode != xtree_errcode_NONE) {
    PERROR("Error object must not be set for a root node\n");
    goto cleanup;
  }

  // An actual error (NULL node) must set it.
  xtree_errobj_reset (&err, 1024);
  if (xtree_node_parent (&err, NULL) != NULL) {
    PERROR("NULL node should return NULL parent\n");
    goto cleanup;
  }
  if (err.libcode == xtree_errcode_NONE) {
    PERROR("NULL node should set the error object\n");
    goto cleanup;
  }

  xtree_errobj_reset (&err, 0);
  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_dump
static int test_node_dump (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };
  FILE *outf = NULL;
  char *fname = NULL;
  char *actual = NULL;

  xtree_node_t *root = NULL;
  xtree_node_t *group = NULL;
  xtree_node_t *leaf1 = NULL;
  xtree_node_t *leaf2 = NULL;
  xtree_node_t *branch = NULL;
  xtree_node_t *empty = NULL;
  xtree_node_t *topatom = NULL;

  /* Expected dump, using the same format produced by xtree_node_dump_file:
   *
   *   - one space of indent per depth level
   *   - parent is printed as "No parent" for a root node, otherwise
   *     the parent's name (which may be the empty string)
   *   - attribute lines use the node's name (which may be the empty
   *     string) between "node:" and ":attr[...]"
   *
   * The tree under test is built below in the same order as this
   * expected string.
   */
  static const char *expected =
    "node:         (root)\n"
    "node:type     [2]\n"
    "node:parent   [No parent]\n"
    "node:nattrs     3\n"
    "node:root:attr[version:1.0]\n"
    "node:root:attr[id:r1]\n"
    "node:root:attr[id:r2]\n"
    "node:nchildren  3\n"
    " node:         ()\n"
    " node:type     [2]\n"
    " node:parent   [root]\n"
    " node:nattrs     3\n"
    " node::attr[kind:group]\n"
    " node::attr[k:v1]\n"
    " node::attr[k:v2]\n"
    " node:nchildren  2\n"
    "  node:         (leaf1)\n"
    "  node:type     [1]\n"
    "  node:parent   []\n"
    "  node:nattrs     3\n"
    "  node:leaf1:attr[id:l1]\n"
    "  node:leaf1:attr[tag:first]\n"
    "  node:leaf1:attr[tag:second]\n"
    "  node:value  [alpha]\n"
    "  node:         ()\n"
    "  node:type     [1]\n"
    "  node:parent   []\n"
    "  node:nattrs     0\n"
    "  node:value  [beta]\n"
    " node:         (branch)\n"
    " node:type     [2]\n"
    " node:parent   [root]\n"
    " node:nattrs     0\n"
    " node:nchildren  1\n"
    "  node:         (empty)\n"
    "  node:type     [2]\n"
    "  node:parent   [branch]\n"
    "  node:nattrs     0\n"
    "  node:nchildren  0\n"
    " node:         (topatom)\n"
    " node:type     [1]\n"
    " node:parent   [root]\n"
    " node:nattrs     1\n"
    " node:topatom:attr[id:t1]\n"
    " node:value  [delta]\n";

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to allocate error object\n");
    goto cleanup;
  }

  /* Root: LIST "root" with a version attribute and two duplicate id
   * attributes, exercising ordered duplicate keys. */
  root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) {
    PERROR ("Failed to create root node\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, root, U ("version"), U ("1.0"))) {
    PERROR ("Failed to add root attribute version\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, root, U ("id"), U ("r1"))) {
    PERROR ("Failed to add root attribute id r1\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, root, U ("id"), U ("r2"))) {
    PERROR ("Failed to add root attribute id r2\n");
    goto cleanup;
  }

  /* Anonymous intermediate LIST node with three attributes (including
   * a duplicate k key) and two children. */
  group = xtree_node_new (&err, root, NULL, xtree_node_type_LIST);
  if (!group) {
    PERROR ("Failed to create group node\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, group, U ("kind"), U ("group"))) {
    PERROR ("Failed to add group attribute kind\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, group, U ("k"), U ("v1"))) {
    PERROR ("Failed to add group attribute k v1\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, group, U ("k"), U ("v2"))) {
    PERROR ("Failed to add group attribute k v2\n");
    goto cleanup;
  }

  /* Named ATOM with a value and duplicate tag attributes. */
  leaf1 = xtree_node_new (&err, group, U ("leaf1"), xtree_node_type_ATOM);
  if (!leaf1) {
    PERROR ("Failed to create leaf1 node\n");
    goto cleanup;
  }
  if (!xtree_node_value_set (&err, leaf1, U ("alpha"))) {
    PERROR ("Failed to set leaf1 value\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, leaf1, U ("id"), U ("l1"))) {
    PERROR ("Failed to add leaf1 attribute id\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, leaf1, U ("tag"), U ("first"))) {
    PERROR ("Failed to add leaf1 attribute tag first\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, leaf1, U ("tag"), U ("second"))) {
    PERROR ("Failed to add leaf1 attribute tag second\n");
    goto cleanup;
  }

  /* Anonymous ATOM with a value but no attributes. */
  leaf2 = xtree_node_new (&err, group, NULL, xtree_node_type_ATOM);
  if (!leaf2) {
    PERROR ("Failed to create leaf2 node\n");
    goto cleanup;
  }
  if (!xtree_node_value_set (&err, leaf2, U ("beta"))) {
    PERROR ("Failed to set leaf2 value\n");
    goto cleanup;
  }

  /* LIST with no attributes that contains a single empty LIST child. */
  branch = xtree_node_new (&err, root, U ("branch"), xtree_node_type_LIST);
  if (!branch) {
    PERROR ("Failed to create branch node\n");
    goto cleanup;
  }

  empty = xtree_node_new (&err, branch, U ("empty"), xtree_node_type_LIST);
  if (!empty) {
    PERROR ("Failed to create empty node\n");
    goto cleanup;
  }

  /* Named ATOM sibling with a value and a single attribute. */
  topatom = xtree_node_new (&err, root, U ("topatom"), xtree_node_type_ATOM);
  if (!topatom) {
    PERROR ("Failed to create topatom node\n");
    goto cleanup;
  }
  if (!xtree_node_value_set (&err, topatom, U ("delta"))) {
    PERROR ("Failed to set topatom value\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, topatom, U ("id"), U ("t1"))) {
    PERROR ("Failed to add topatom attribute id\n");
    goto cleanup;
  }

  /* Dump to a temp file under /tmp, slurp it back, compare. */
  if (!fdump (&fname, &outf)) {
    PERROR ("Failed to create temporary dump file\n");
    goto cleanup;
  }

  xtree_node_dump_file (root, outf, 0);

  if (fclose (outf) != 0) {
    PERROR ("Failed to close temporary dump file\n");
    outf = NULL;
    goto cleanup;
  }
  outf = NULL;

  actual = fslurp (fname);
  if (!actual) {
    PERROR ("Failed to read temporary dump file [%s]\n", fname);
    goto cleanup;
  }

  if (strcmp (actual, expected) != 0) {
    PERROR ("Dump does not match expected output\n"
            "--- expected ---\n%s"
            "--- actual ---\n%s",
            expected, actual);
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  if (outf)
    fclose (outf);
  if (fname) {
    remove (fname);
    free (fname);
  }
  free (actual);
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_node_dump_str
static int test_node_dump_str (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };
  FILE *outf = NULL;
  char *fname = NULL;
  char *from_file = NULL;
  char *str = NULL;
  char *str2 = NULL;

  xtree_node_t *root = NULL;
  xtree_node_t *leaf = NULL;
  xtree_node_t *sub = NULL;

  /* Same format as xtree_node_dump_file() at depth 0. */
  static const char *expected =
    "node:         (root)\n"
    "node:type     [2]\n"
    "node:parent   [No parent]\n"
    "node:nattrs     2\n"
    "node:root:attr[k:v1]\n"
    "node:root:attr[k:v2]\n"
    "node:nchildren  2\n"
    " node:         (leaf)\n"
    " node:type     [1]\n"
    " node:parent   [root]\n"
    " node:nattrs     1\n"
    " node:leaf:attr[id:l1]\n"
    " node:value  [alpha]\n"
    " node:         ()\n"
    " node:type     [2]\n"
    " node:parent   [root]\n"
    " node:nattrs     0\n"
    " node:nchildren  0\n";

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR ("Failed to allocate error object\n");
    goto cleanup;
  }

  root = xtree_node_new (&err, NULL, U ("root"), xtree_node_type_LIST);
  if (!root) {
    PERROR ("Failed to create root node\n");
    goto cleanup;
  }
  if (!xtree_node_attr_new (&err, root, U ("k"), U ("v1")) ||
      !xtree_node_attr_new (&err, root, U ("k"), U ("v2"))) {
    PERROR ("Failed to add root attributes\n");
    goto cleanup;
  }

  leaf = xtree_node_new (&err, root, U ("leaf"), xtree_node_type_ATOM);
  if (!leaf) {
    PERROR ("Failed to create leaf node\n");
    goto cleanup;
  }
  if (!xtree_node_value_set (&err, leaf, U ("alpha")) ||
      !xtree_node_attr_new (&err, leaf, U ("id"), U ("l1"))) {
    PERROR ("Failed to set up leaf node\n");
    goto cleanup;
  }

  sub = xtree_node_new (&err, root, NULL, xtree_node_type_LIST);
  if (!sub) {
    PERROR ("Failed to create anonymous list node\n");
    goto cleanup;
  }

  /* 1. The returned string matches the expected dump. */
  str = xtree_node_dump_str (root, 0);
  if (!str) {
    PERROR ("xtree_node_dump_str returned NULL\n");
    goto cleanup;
  }
  if (strcmp (str, expected) != 0) {
    PERROR ("Dump string does not match expected output\n"
            "--- expected ---\n%s"
            "--- actual ---\n%s",
            expected, str);
    goto cleanup;
  }

  /* 2. The string dump must be identical to the file dump, at depth 0 and
   *    at a non-zero depth. */
  for (size_t depth = 0; depth < 3; depth += 2) {
    if (depth) {
      str2 = xtree_node_dump_str (root, depth);
      if (!str2) {
        PERROR ("xtree_node_dump_str returned NULL at depth %zu\n", depth);
        goto cleanup;
      }
    }

    if (!fdump (&fname, &outf)) {
      PERROR ("Failed to create temporary dump file\n");
      goto cleanup;
    }
    xtree_node_dump_file (root, outf, depth);
    if (fclose (outf) != 0) {
      PERROR ("Failed to close temporary dump file\n");
      outf = NULL;
      goto cleanup;
    }
    outf = NULL;

    free (from_file);
    from_file = fslurp (fname);
    remove (fname);
    free (fname);
    fname = NULL;
    if (!from_file) {
      PERROR ("Failed to read temporary dump file\n");
      goto cleanup;
    }

    const char *cmp = depth ? str2 : str;
    if (strcmp (cmp, from_file) != 0) {
      PERROR ("Dump string differs from dump file at depth %zu\n"
              "--- file ---\n%s--- string ---\n%s",
              depth, from_file, cmp);
      goto cleanup;
    }
  }

  ret = EXIT_SUCCESS;

cleanup:
  if (outf)
    fclose (outf);
  if (fname) {
    remove (fname);
    free (fname);
  }
  free (from_file);
  /* *dst and the return value are the same buffer: free it once. */
  free (str);
  free (str2);
  xtree_node_free (&root);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

// name: test_child_append_reparents
static int test_child_append_reparents (void)
{
  int ret = EXIT_FAILURE;
  struct xtree_errobj_t err = { 0 };

  if (!(xtree_errobj_reset (&err, 1024))) {
    PERROR("Failed to allocate error object\n");
    goto cleanup;
  }

  xtree_node_t *parent_a = xtree_node_new (&err, NULL, U ("parent_a"), xtree_node_type_LIST);
  xtree_node_t *parent_b = xtree_node_new (&err, NULL, U ("parent_b"), xtree_node_type_LIST);
  if (!parent_a || !parent_b) goto cleanup;

  xtree_node_t *child = xtree_node_new (&err, parent_a, U ("child"), xtree_node_type_ATOM);
  if (!child) goto cleanup;

  if (xtree_node_child_count (parent_a) != 1) {
    PERROR("parent_a should start with 1 child\n");
    goto cleanup;
  }
  if (xtree_node_child_count (parent_b) != 0) {
    PERROR("parent_b should start with 0 children\n");
    goto cleanup;
  }
  if (xtree_node_parent (&err, child) != parent_a) {
    PERROR("Child should initially report parent_a\n");
    goto cleanup;
  }

  // Appending a child that is already attached to another parent must
  // re-parent it: the child is removed from parent_a and appended to
  // parent_b. This mirrors the re-parenting contract documented for
  // xtree_node_child_attach().
  xtree_node_t *res = xtree_node_child_append (&err, parent_b, child);
  if (res != child) {
    PERROR("child_append should return the appended child\n");
    goto cleanup;
  }

  if (xtree_node_child_count (parent_a) != 0) {
    PERROR("parent_a should have 0 children after re-parenting, got %zu\n",
           xtree_node_child_count (parent_a));
    goto cleanup;
  }
  if (xtree_node_child_count (parent_b) != 1) {
    PERROR("parent_b should have 1 child after re-parenting, got %zu\n",
           xtree_node_child_count (parent_b));
    goto cleanup;
  }
  if (xtree_node_child_get (&err, parent_b, 0) != child) {
    PERROR("parent_b's child should be the re-parented node\n");
    goto cleanup;
  }
  if (xtree_node_parent (&err, child) != parent_b) {
    PERROR("Child should report parent_b after re-parenting\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_node_free (&parent_a);
  xtree_node_free (&parent_b);
  dumperr (&err);
  xtree_errobj_reset (&err, 0);
  return ret;
}

/* ------------------------------------------------------------------
 * Tests for xtree_reader_t
 *
 * Notes on the assumptions made by these tests:
 *
 *   - xtree_reader_get() and xtree_reader_peek() return EOF when there
 *     is nothing left to read.
 *   - The absolute starting values of xtree_reader_line() and
 *     xtree_reader_cpos() are not assumed (0-based or 1-based); the
 *     tests record the starting values and check relative changes.
 *   - There is no whitespace handling in the reader: every character of
 *     the input, whitespace included, is returned as-is by get and peek.
 *   - A newline moves the reader to the next line and resets the
 *     character position to its starting value.
 *   - xtree_reader_unget() only works once: it is never called twice
 *     without an intervening xtree_reader_get() (or before the first
 *     get), as that behaviour is undefined.
 *   - xtree_reader_error() returns NULL when the reader has no error,
 *     and otherwise a pointer to a read-only xtree_errobj_t that is
 *     owned by the reader (the caller does not free or reset it).
 * ------------------------------------------------------------------ */

/* Check that the next character returned by the reader is `expected`.
 * Returns true on a match, false (after reporting the mismatch)
 * otherwise. */
static bool rdr_expect_get (xtree_reader_t *reader, int expected)
{
  int got = xtree_reader_get (reader);
  if (got != expected) {
    PERROR ("Expected get to return [%i], got [%i]\n", expected, got);
    return false;
  }
  return true;
}

/* Report every field of an error object returned by the reader. */
static void rdr_print_errobj (const struct xtree_errobj_t *err)
{
  PERROR ("errobj: libcode=%i libmsg=[%.*s] syscode=%i sysmsg=[%.*s] "
          "src=[%.*s:%i] message=[%s] message_len=%zu\n",
          (int)err->libcode, (int)sizeof err->libmsg, err->libmsg,
          err->syscode, (int)sizeof err->sysmsg, err->sysmsg,
          (int)sizeof err->srcfile, err->srcfile, err->srcline,
          err->message ? err->message : "", err->message_len);
}

/* Check that the reader has no error: xtree_reader_error() must return
 * NULL. If it does not, the contents of the error object are reported.
 * Returns true if there is no error. */
static bool rdr_expect_noerror (const xtree_reader_t *reader)
{
  const struct xtree_errobj_t *err = xtree_reader_error (reader);
  if (err) {
    PERROR ("Reader should not have an error object\n");
    rdr_print_errobj (err);
    return false;
  }
  return true;
}

/* Check that an error object returned by the reader is well-formed: it
 * records an error (libcode or syscode set), the fixed-size strings are
 * all NUL-terminated within their buffers, and the dynamic message, if
 * present, is NUL-terminated within message_len. Returns true if the
 * object is well-formed. */
static bool rdr_expect_wellformed_errobj (const struct xtree_errobj_t *err)
{
  if (!err) {
    PERROR ("Error object is NULL\n");
    return false;
  }
  if (!err->libcode && !err->syscode) {
    PERROR ("Error object is set but records neither a libcode nor a "
            "syscode\n");
    rdr_print_errobj (err);
    return false;
  }
  if (!memchr (err->sysmsg, '\0', sizeof err->sysmsg) ||
      !memchr (err->libmsg, '\0', sizeof err->libmsg) ||
      !memchr (err->srcfile, '\0', sizeof err->srcfile)) {
    PERROR ("Error object has an unterminated fixed-size string\n");
    return false;
  }
  if (err->message && !memchr (err->message, '\0', err->message_len)) {
    PERROR ("Error object message is not terminated within message_len\n");
    return false;
  }
  return true;
}

// name: test_reader_create_free
static int test_reader_create_free (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("abc"));
  if (!reader) {
    PERROR ("Failed to create reader from string\n");
    goto cleanup;
  }

  if (!rdr_expect_noerror (reader))
    goto cleanup;
  if (xtree_reader_eof (reader)) {
    PERROR ("Reader over non-empty input must not start at EOF\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_free_null_safety
static int test_reader_free_null_safety (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("abc"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Test standard free
  xtree_reader_free (&reader);
  if (reader != NULL) {
    PERROR ("xtree_reader_free should set the pointer to NULL\n");
    goto cleanup;
  }

  // Test freeing NULL pointer (should not crash)
  xtree_reader_free (&reader);
  xtree_reader_free (NULL);

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_str_null_input
static int test_reader_str_null_input (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", NULL);
  if (reader != NULL) {
    PERROR ("Creating a reader from a NULL string should return NULL\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_empty_input
static int test_reader_empty_input (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U (""));
  if (!reader) {
    PERROR ("Failed to create reader from the empty string\n");
    goto cleanup;
  }

  if (xtree_reader_peek (reader) != EOF) {
    PERROR ("Peek on empty input should return EOF\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should report EOF after reading empty input\n");
    goto cleanup;
  }
  // Reaching EOF is not an error.
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_get_sequence
static int test_reader_get_sequence (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("abc"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'c'))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_eof_transitions
static int test_reader_eof_transitions (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("x"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  if (xtree_reader_eof (reader)) {
    PERROR ("Reader must not be at EOF before reading anything\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, 'x'))
    goto cleanup;

  // Reading past the end returns EOF and sets the EOF state.
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should report EOF after reading past the end\n");
    goto cleanup;
  }

  // EOF is sticky: further reads keep returning EOF without erroring.
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("EOF state should persist on repeated reads\n");
    goto cleanup;
  }
  // Reaching EOF must not set the error object.
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_peek_no_advance
static int test_reader_peek_no_advance (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("xy"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  size_t line = xtree_reader_line (reader);
  size_t cpos = xtree_reader_cpos (reader);

  // Peeking repeatedly returns the same character...
  if (xtree_reader_peek (reader) != 'x') {
    PERROR ("First peek should return [x]\n");
    goto cleanup;
  }
  if (xtree_reader_peek (reader) != 'x') {
    PERROR ("Second peek should still return [x]\n");
    goto cleanup;
  }

  // ...and does not move the position.
  if (xtree_reader_line (reader) != line ||
      xtree_reader_cpos (reader) != cpos) {
    PERROR ("Peek must not change the line number or character position\n");
    goto cleanup;
  }

  // The peeked character is then the one that get returns.
  if (!rdr_expect_get (reader, 'x'))
    goto cleanup;
  if (xtree_reader_peek (reader) != 'y') {
    PERROR ("Peek after get should return [y]\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, 'y'))
    goto cleanup;

  // Peeking at the end returns EOF.
  if (xtree_reader_peek (reader) != EOF) {
    PERROR ("Peek at the end of input should return EOF\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_whitespace_returned
static int test_reader_whitespace_returned (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U (" \t\r\n x "));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Every whitespace character is significant and is returned as-is.
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, '\t'))
    goto cleanup;
  if (!rdr_expect_get (reader, '\r'))
    goto cleanup;
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, 'x'))
    goto cleanup;
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_whitespace_only_input
static int test_reader_whitespace_only_input (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("  \n\t"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Whitespace-only input is returned character by character; it is
  // not mistaken for an empty input.
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (!rdr_expect_get (reader, '\t'))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should be at EOF after reading all whitespace\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_peek_whitespace
static int test_reader_peek_whitespace (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U (" x"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  size_t line = xtree_reader_line (reader);
  size_t cpos = xtree_reader_cpos (reader);

  // Whitespace is returned by peek just like any other character, and
  // peeking does not move the position.
  if (xtree_reader_peek (reader) != ' ') {
    PERROR ("Peek should return the leading space\n");
    goto cleanup;
  }
  if (xtree_reader_line (reader) != line ||
      xtree_reader_cpos (reader) != cpos) {
    PERROR ("Peek must not change the position\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, 'x'))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_line_tracking
static int test_reader_line_tracking (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("a\nb\n\nc"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Each newline is returned and advances the line by one.
  size_t start = xtree_reader_line (reader);

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (xtree_reader_line (reader) != start) {
    PERROR ("Line should not change after reading [a]\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (xtree_reader_line (reader) != start + 1) {
    PERROR ("Line should be %zu after the first newline, got %zu\n",
            start + 1, xtree_reader_line (reader));
    goto cleanup;
  }
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'c'))
    goto cleanup;
  if (xtree_reader_line (reader) != start + 3) {
    PERROR ("Line should be %zu after reading everything, got %zu\n",
            start + 3, xtree_reader_line (reader));
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_cpos_tracking
static int test_reader_cpos_tracking (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  xtree_reader_t *multi = NULL;

  reader = xtree_reader_str ("test", U ("abc"));
  multi = xtree_reader_str ("test", U ("ab\ncd"));
  if (!reader || !multi) {
    PERROR ("Failed to create readers\n");
    goto cleanup;
  }

  // Each character read advances the character position by one.
  size_t start = xtree_reader_cpos (reader);
  for (size_t i=0; i<3; i++) {
    if (xtree_reader_cpos (reader) != start + i) {
      PERROR ("Before reading character %zu: expected cpos %zu, got %zu\n",
              i, start + i, xtree_reader_cpos (reader));
      goto cleanup;
    }
    if (xtree_reader_get (reader) == EOF) {
      PERROR ("Unexpected EOF at character %zu\n", i);
      goto cleanup;
    }
  }
  if (xtree_reader_cpos (reader) != start + 3) {
    PERROR ("After reading 3 characters: expected cpos %zu, got %zu\n",
            start + 3, xtree_reader_cpos (reader));
    goto cleanup;
  }

  // A newline resets the character position.
  start = xtree_reader_cpos (multi);
  if (!rdr_expect_get (multi, 'a'))
    goto cleanup;
  if (!rdr_expect_get (multi, 'b'))
    goto cleanup;
  if (xtree_reader_cpos (multi) != start + 2) {
    PERROR ("Expected cpos %zu before the newline, got %zu\n",
            start + 2, xtree_reader_cpos (multi));
    goto cleanup;
  }
  if (!rdr_expect_get (multi, '\n'))
    goto cleanup;
  if (xtree_reader_cpos (multi) != start) {
    PERROR ("Newline should reset cpos to %zu, got %zu\n",
            start, xtree_reader_cpos (multi));
    goto cleanup;
  }
  if (!rdr_expect_get (multi, 'c'))
    goto cleanup;
  if (xtree_reader_cpos (multi) != start + 1) {
    PERROR ("Expected cpos %zu after [c], got %zu\n",
            start + 1, xtree_reader_cpos (multi));
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  xtree_reader_free (&multi);
  return ret;
}

// name: test_reader_unget_basic
static int test_reader_unget_basic (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("ab"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;

  xtree_reader_unget (reader);
  if (xtree_reader_peek (reader) != 'a') {
    PERROR ("Peek after unget should return the ungotten [a]\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;

  xtree_reader_unget (reader);
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_unget_repeated_cycles
static int test_reader_unget_repeated_cycles (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  static const char *input = "abc";

  reader = xtree_reader_str ("test", (const unsigned char *)input);
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Unget only works once without an intervening get, but it may be used
  // again after each get: every character can be read, ungotten and read
  // again, all the way through the input.
  for (size_t i=0; input[i]; i++) {
    if (!rdr_expect_get (reader, input[i]))
      goto cleanup;
    xtree_reader_unget (reader);
    if (!rdr_expect_get (reader, input[i]))
      goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_unget_restores_position
static int test_reader_unget_restores_position (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  const int expected[3] = { 'a', '\n', 'b' };
  size_t lines[3];
  size_t cposs[3];

  reader = xtree_reader_str ("test", U ("a\nb"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // For each character: record the position, get it, unget it, and check
  // that the position is restored. This includes stepping back across the
  // newline. Unget is only used once per get.
  for (size_t i=0; i<3; i++) {
    lines[i] = xtree_reader_line (reader);
    cposs[i] = xtree_reader_cpos (reader);

    if (!rdr_expect_get (reader, expected[i]))
      goto cleanup;

    xtree_reader_unget (reader);
    if (xtree_reader_line (reader) != lines[i]) {
      PERROR ("Unget after character %zu: expected line %zu, got %zu\n",
              i, lines[i], xtree_reader_line (reader));
      goto cleanup;
    }
    if (xtree_reader_cpos (reader) != cposs[i]) {
      PERROR ("Unget after character %zu: expected cpos %zu, got %zu\n",
              i, cposs[i], xtree_reader_cpos (reader));
      goto cleanup;
    }

    // Re-reading must reproduce the same character, and leave the
    // position where a plain get would have left it.
    if (!rdr_expect_get (reader, expected[i]))
      goto cleanup;
  }

  // After the re-reads the reader must be at the end of the input, on the
  // second line.
  if (xtree_reader_line (reader) != lines[2]) {
    PERROR ("Expected line %zu at the end, got %zu\n",
            lines[2], xtree_reader_line (reader));
    goto cleanup;
  }
  if (xtree_reader_cpos (reader) != cposs[2] + 1) {
    PERROR ("Expected cpos %zu at the end, got %zu\n",
            cposs[2] + 1, xtree_reader_cpos (reader));
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_unget_whitespace
static int test_reader_unget_whitespace (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("a b\nc"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // Whitespace characters can be ungotten like any other, including a
  // newline, which must restore the line number and character position.
  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;

  xtree_reader_unget (reader);
  if (xtree_reader_peek (reader) != ' ') {
    PERROR ("Peek after unget should return the ungotten space\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, ' '))
    goto cleanup;
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;

  size_t line = xtree_reader_line (reader);
  size_t cpos = xtree_reader_cpos (reader);

  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (xtree_reader_line (reader) != line + 1) {
    PERROR ("Newline should advance the line to %zu, got %zu\n",
            line + 1, xtree_reader_line (reader));
    goto cleanup;
  }

  xtree_reader_unget (reader);
  if (xtree_reader_line (reader) != line ||
      xtree_reader_cpos (reader) != cpos) {
    PERROR ("Unget of newline should restore line %zu cpos %zu, "
            "got line %zu cpos %zu\n", line, cpos,
            xtree_reader_line (reader), xtree_reader_cpos (reader));
    goto cleanup;
  }
  if (!rdr_expect_get (reader, '\n'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'c'))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_high_bytes
static int test_reader_high_bytes (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  // Bytes with the high bit set (as found in UTF-8 text) must be returned
  // as values in the range 0..255, never as negative values. In
  // particular, a 0xFF byte must not be confused with EOF.
  static const char input[] = {
    (char)0xff, (char)0xc3, (char)0xa9, (char)0x80, 'z', '\0'
  };
  static const int expected[] = { 0xff, 0xc3, 0xa9, 0x80, 'z' };

  reader = xtree_reader_str ("test", (const unsigned char *)input);
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  for (size_t i=0; i<sizeof expected / sizeof expected[0]; i++) {
    int p = xtree_reader_peek (reader);
    if (p != expected[i]) {
      PERROR ("Character %zu: expected peek to return [%i], got [%i]\n",
              i, expected[i], p);
      goto cleanup;
    }
    if (!rdr_expect_get (reader, expected[i]))
      goto cleanup;
    if (!rdr_expect_noerror (reader))
      goto cleanup;
  }

  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_unget_after_eof
static int test_reader_unget_after_eof (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  xtree_reader_t *empty = NULL;

  reader = xtree_reader_str ("test", U ("ab"));
  empty = xtree_reader_str ("test", U (""));
  if (!reader || !empty) {
    PERROR ("Failed to create readers\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;

  size_t line = xtree_reader_line (reader);
  size_t cpos = xtree_reader_cpos (reader);

  // A get that returns EOF consumed nothing, so unget must not give back
  // a character: the next get must return EOF again and the position
  // must be unchanged.
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  // A get after seeing EOF must do nothing; we should be able to call get
  // repeatedly and expect EOF on each call.
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;


  // This ungets "b", setting the character position to 1
  xtree_reader_unget (reader);

  if (xtree_reader_line (reader) != line ||
      xtree_reader_cpos (reader) != cpos) {
    PERROR ("Unget after EOF changed the position: expected line %zu cpos "
            "%zu, got line %zu cpos %zu\n", line, cpos,
            xtree_reader_line (reader), xtree_reader_cpos (reader));
    goto cleanup;
  }
  if (xtree_reader_peek (reader) != EOF) {
    PERROR ("Peek after unget at EOF should still return EOF\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  // The same holds for input that is empty to begin with.
  line = xtree_reader_line (empty);
  cpos = xtree_reader_cpos (empty);

  if (!rdr_expect_get (empty, EOF))
    goto cleanup;
  xtree_reader_unget (empty);
  if (!rdr_expect_get (empty, EOF))
    goto cleanup;
  if (xtree_reader_line (empty) != line ||
      xtree_reader_cpos (empty) != cpos) {
    PERROR ("Unget after EOF on empty input changed the position\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  xtree_reader_free (&empty);
  return ret;
}

// name: test_reader_input_copied
static int test_reader_input_copied (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  char buf[] = "abc";

  reader = xtree_reader_str ("test", (const unsigned char *)buf);
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // The reader owns a copy, so mutating the caller's buffer afterwards
  // must not affect what the reader returns.
  memset (buf, 'Z', sizeof buf - 1);

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;
  if (!rdr_expect_get (reader, 'c'))
    goto cleanup;
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_independent_readers
static int test_reader_independent_readers (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *r1 = NULL;
  xtree_reader_t *r2 = NULL;

  r1 = xtree_reader_str ("one", U ("abc"));
  r2 = xtree_reader_str ("two", U ("abc"));
  if (!r1 || !r2) {
    PERROR ("Failed to create readers\n");
    goto cleanup;
  }

  size_t start = xtree_reader_cpos (r2);

  if (!rdr_expect_get (r1, 'a'))
    goto cleanup;
  if (!rdr_expect_get (r1, 'b'))
    goto cleanup;

  // r2 must be unaffected by reads on r1.
  if (xtree_reader_cpos (r2) != start) {
    PERROR ("Reading from one reader changed the position of another\n");
    goto cleanup;
  }
  if (!rdr_expect_get (r2, 'a'))
    goto cleanup;
  if (!rdr_expect_get (r1, 'c'))
    goto cleanup;
  if (!rdr_expect_get (r2, 'b'))
    goto cleanup;

  // Freeing one must not disturb the other.
  xtree_reader_free (&r1);
  if (!rdr_expect_get (r2, 'c'))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&r1);
  xtree_reader_free (&r2);
  return ret;
}

// name: test_reader_error_none_on_success
static int test_reader_error_none_on_success (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  const struct xtree_errobj_t *err = NULL;

  reader = xtree_reader_str ("test", U ("a b\nc"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  // No error object on a fresh reader...
  err = xtree_reader_error (reader);
  if (err != NULL) {
    PERROR ("Fresh reader should return a NULL error object\n");
    rdr_print_errobj (err);
    goto cleanup;
  }

  // ...nor after any of the normal operations.
  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  if (xtree_reader_peek (reader) != ' ') {
    PERROR ("Peek should return the space\n");
    goto cleanup;
  }
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  // Unget requires a preceding get, which was done above.
  xtree_reader_unget (reader);
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  while (xtree_reader_get (reader) != EOF)
    ;
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  // Neither does reading again after EOF.
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_error_query_idempotent
static int test_reader_error_query_idempotent (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;

  reader = xtree_reader_str ("test", U ("ab"));
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  if (!rdr_expect_get (reader, 'a'))
    goto cleanup;

  size_t line = xtree_reader_line (reader);
  size_t cpos = xtree_reader_cpos (reader);

  // Querying the error (any number of times) is a pure read: it must
  // not change the result of the query or the position of the reader.
  for (size_t i=0; i<3; i++) {
    if (!rdr_expect_noerror (reader))
      goto cleanup;
  }

  if (xtree_reader_line (reader) != line ||
      xtree_reader_cpos (reader) != cpos) {
    PERROR ("Querying the error must not change the reader position\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, 'b'))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

// name: test_reader_error_null_reader
static int test_reader_error_null_reader (void)
{
  // A NULL reader must be handled without crashing. What it reports is
  // up to the library: either NULL, or a well-formed error object.
  const struct xtree_errobj_t *err = xtree_reader_error (NULL);
  if (err && !rdr_expect_wellformed_errobj (err))
    return EXIT_FAILURE;

  return EXIT_SUCCESS;
}

// name: test_reader_roundtrip
static int test_reader_roundtrip (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  static const char *input = "foo bar\n  baz\tqux\n";
  char out[64];
  size_t n = 0;
  int c;

  // The reader reproduces its input exactly.
  reader = xtree_reader_str ("test", (const unsigned char *)input);
  if (!reader) {
    PERROR ("Failed to create reader\n");
    goto cleanup;
  }

  while ((c = xtree_reader_get (reader)) != EOF) {
    if (n + 1 >= sizeof out) {
      PERROR ("Reader returned more characters than the input holds\n");
      goto cleanup;
    }
    out[n++] = (char)c;
  }
  out[n] = '\0';

  if (strcmp (out, input) != 0) {
    PERROR ("Roundtrip mismatch, got [%s]\n", out);
    goto cleanup;
  }
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should be at EOF after the roundtrip\n");
    goto cleanup;
  }

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  return ret;
}

/* ------------------------------------------------------------------
 * Tests for xtree_reader_file()
 *
 * Assumptions:
 *   - xtree_reader_file() does NOT take ownership of the FILE*: the test
 *     closes it itself, after freeing the reader.
 *   - The FILE* stays open for the whole life of the reader (the reader
 *     may read lazily).
 *   - Behaviour must be identical to xtree_reader_str() for the same data.
 *
 * Add to the includes:   (nothing new; fdump() already pulls in what we need)
 * Add to the TEST list:  test_reader_file_basic, (const unsigned char *)
 *                        test_reader_file_large,
 *                        test_reader_file_null_input
 * ------------------------------------------------------------------ */

/* Write `len` bytes of `data` to a new temporary file (using fdump() for
 * the name), close it, and return the filename in *dst_fname (caller
 * must remove() and free() it). Returns true on success. */
static bool rdr_write_tmpfile (const char *data, size_t len, char **dst_fname)
{
  FILE *outf = NULL;
  char *fname = NULL;

  if (!fdump (&fname, &outf)) {
    PERROR ("Failed to create temporary file\n");
    return false;
  }

  if (len && fwrite (data, 1, len, outf) != len) {
    PERROR ("Failed to write test data to [%s]\n", fname);
    fclose (outf);
    remove (fname);
    free (fname);
    return false;
  }

  if (fclose (outf) != 0) {
    PERROR ("Failed to close [%s]\n", fname);
    remove (fname);
    free (fname);
    return false;
  }

  *dst_fname = fname;
  return true;
}

// name: test_reader_file_basic
static int test_reader_file_basic (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  char *fname = NULL;
  FILE *inf = NULL;

  /* Includes whitespace, blank lines and high bytes (0xff must not be
   * confused with EOF). */
  static const char data[] = { 'a', 'b', '\n', 'c', ' ', '\n', '\n',
                               (char)0xff, '\t', 'z' };
  static const int expected[] = { 'a', 'b', '\n', 'c', ' ', '\n', '\n',
                                  0xff, '\t', 'z' };
  static const size_t n = sizeof expected / sizeof expected[0];

  if (!rdr_write_tmpfile (data, sizeof data, &fname))
    goto cleanup;

  inf = fopen (fname, "rb");
  if (!inf) {
    PERROR ("Failed to reopen [%s] for reading\n", fname);
    goto cleanup;
  }

  reader = xtree_reader_file ("test", inf);
  if (!reader) {
    PERROR ("Failed to create reader from file\n");
    goto cleanup;
  }
  if (!rdr_expect_noerror (reader))
    goto cleanup;
  if (xtree_reader_eof (reader)) {
    PERROR ("Reader over a non-empty file must not start at EOF\n");
    goto cleanup;
  }

  size_t line0 = xtree_reader_line (reader);
  size_t cpos0 = xtree_reader_cpos (reader);
  size_t nl = 0;

  for (size_t i=0; i<n; i++) {
    // peek must agree with get and must not move the position
    size_t line = xtree_reader_line (reader);
    size_t cpos = xtree_reader_cpos (reader);
    int p = xtree_reader_peek (reader);
    if (p != expected[i]) {
      PERROR ("Character %zu: expected peek [%i], got [%i]\n",
              i, expected[i], p);
      goto cleanup;
    }
    if (xtree_reader_line (reader) != line ||
        xtree_reader_cpos (reader) != cpos) {
      PERROR ("Peek changed the position at character %zu\n", i);
      goto cleanup;
    }

    if (!rdr_expect_get (reader, expected[i]))
      goto cleanup;
    if (expected[i] == '\n')
      nl++;

    // unget/get round trip restores and then reproduces the position
    xtree_reader_unget (reader);
    if (xtree_reader_line (reader) != line ||
        xtree_reader_cpos (reader) != cpos) {
      PERROR ("Unget did not restore the position at character %zu\n", i);
      goto cleanup;
    }
    if (!rdr_expect_get (reader, expected[i]))
      goto cleanup;

    if (!rdr_expect_noerror (reader))
      goto cleanup;
  }

  // Line/cpos after consuming everything: three newlines were read, and
  // the last line holds 0xff, '\t', 'z'.
  if (xtree_reader_line (reader) != line0 + nl) {
    PERROR ("Expected line %zu at the end, got %zu\n",
            line0 + nl, xtree_reader_line (reader));
    goto cleanup;
  }
  if (xtree_reader_cpos (reader) != cpos0 + 3) {
    PERROR ("Expected cpos %zu at the end, got %zu\n",
            cpos0 + 3, xtree_reader_cpos (reader));
    goto cleanup;
  }

  // EOF, and it is sticky and not an error.
  if (xtree_reader_peek (reader) != EOF) {
    PERROR ("Peek at the end of the file should return EOF\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should report EOF after reading the whole file\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  if (inf)
    fclose (inf);
  if (fname) {
    remove (fname);
    free (fname);
  }
  return ret;
}

// name: test_reader_file_large
static int test_reader_file_large (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  char *fname = NULL;
  char *data = NULL;
  FILE *inf = NULL;

  /* Larger than any plausible internal buffer, so that refills are
   * exercised. Every 80th byte is a newline. */
  const size_t len = 100000;
  size_t nl = 0;

  data = malloc (len);
  if (!data) {
    PERROR ("Failed to allocate test data\n");
    goto cleanup;
  }
  for (size_t i=0; i<len; i++) {
    if (i % 80 == 79) {
      data[i] = '\n';
      nl++;
    } else {
      data[i] = (char)('a' + (i % 26));
    }
  }

  if (!rdr_write_tmpfile (data, len, &fname))
    goto cleanup;

  inf = fopen (fname, "rb");
  if (!inf) {
    PERROR ("Failed to reopen [%s] for reading\n", fname);
    goto cleanup;
  }

  reader = xtree_reader_file ("test", inf);
  if (!reader) {
    PERROR ("Failed to create reader from file\n");
    goto cleanup;
  }

  size_t line0 = xtree_reader_line (reader);

  for (size_t i=0; i<len; i++) {
    int c = xtree_reader_get (reader);
    if (c != (unsigned char)data[i]) {
      PERROR ("Byte %zu: expected [%i], got [%i]\n",
              i, (unsigned char)data[i], c);
      goto cleanup;
    }
    // Exercise unget across (likely) buffer boundaries too.
    if (i % 4093 == 0) {
      xtree_reader_unget (reader);
      if (!rdr_expect_get (reader, (unsigned char)data[i]))
        goto cleanup;
    }
  }

  if (xtree_reader_line (reader) != line0 + nl) {
    PERROR ("Expected line %zu at the end, got %zu\n",
            line0 + nl, xtree_reader_line (reader));
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should be at EOF after reading the whole file\n");
    goto cleanup;
  }
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  if (inf)
    fclose (inf);
  if (fname) {
    remove (fname);
    free (fname);
  }
  free (data);
  return ret;
}

// name: test_reader_file_null_input
static int test_reader_file_null_input (void)
{
  int ret = EXIT_FAILURE;
  xtree_reader_t *reader = NULL;
  char *fname = NULL;
  FILE *inf = NULL;

  // A NULL FILE* must be rejected.
  reader = xtree_reader_file ("test", NULL);
  if (reader != NULL) {
    PERROR ("Creating a reader from a NULL FILE* should return NULL\n");
    goto cleanup;
  }

  // An empty file is valid input and yields immediate EOF, no error.
  if (!rdr_write_tmpfile ("", 0, &fname))
    goto cleanup;
  inf = fopen (fname, "rb");
  if (!inf) {
    PERROR ("Failed to reopen [%s] for reading\n", fname);
    goto cleanup;
  }
  reader = xtree_reader_file ("test", inf);
  if (!reader) {
    PERROR ("Failed to create reader from an empty file\n");
    goto cleanup;
  }
  if (xtree_reader_peek (reader) != EOF) {
    PERROR ("Peek on an empty file should return EOF\n");
    goto cleanup;
  }
  if (!rdr_expect_get (reader, EOF))
    goto cleanup;
  if (!xtree_reader_eof (reader)) {
    PERROR ("Reader should report EOF on an empty file\n");
    goto cleanup;
  }
  if (!rdr_expect_noerror (reader))
    goto cleanup;

  ret = EXIT_SUCCESS;

cleanup:
  xtree_reader_free (&reader);
  if (inf)
    fclose (inf);
  if (fname) {
    remove (fname);
    free (fname);
  }
  return ret;
}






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
    TEST (basic_test),
    TEST (test_create_root_list_node),
    TEST (test_create_root_atom_node),
    TEST (test_node_free_null_safety),
    TEST (test_atom_value_set_get),
    TEST (test_atom_value_on_list),
    TEST (test_attribute_add_get),
    TEST (test_attribute_update),
    TEST (test_attribute_update_nonexistent),
    TEST (test_attribute_duplicate_names),
    TEST (test_child_append),
    TEST (test_child_detach_middle),
    TEST (test_child_detach_bounds),
    TEST (test_child_insert_at_position),
    TEST (test_child_attach_bounds_append),
    TEST (test_node_reparenting),

    /* New tests for previously uncovered API */
    TEST (test_node_type_string),
    TEST (test_node_name_get_set),
    TEST (test_node_name_optional),
    TEST (test_node_type_get),
    TEST (test_node_type_get_invalid_create),
    TEST (test_node_parent),
    TEST (test_value_append),
    TEST (test_child_find),
    TEST (test_child_append_api),
    TEST (test_child_append_invalid),
    TEST (test_attr_count),
    TEST (test_attr_value_get_named_ordinal),
    TEST (test_attr_duplicate_names_get1_vs_ordinal),
    TEST (test_parent_after_attach),

    /* Tests for the clarified contract */
    TEST (test_attr_new_null_params),
    TEST (test_node_new_invalid_parent_and_type),
    TEST (test_value_append_no_existing),
    TEST (test_free_detaches_from_parent),
    TEST (test_child_count_and_get_invalid),
    TEST (test_parent_err_only_on_error),
    TEST (test_node_dump),
    TEST (test_node_dump_str),
    TEST (test_child_append_reparents),

    /* Tests for xtree_reader_t */
    TEST (test_reader_create_free),
    TEST (test_reader_free_null_safety),
    TEST (test_reader_str_null_input),
    TEST (test_reader_empty_input),
    TEST (test_reader_get_sequence),
    TEST (test_reader_eof_transitions),
    TEST (test_reader_peek_no_advance),
    TEST (test_reader_whitespace_returned),
    TEST (test_reader_whitespace_only_input),
    TEST (test_reader_peek_whitespace),
    TEST (test_reader_line_tracking),
    TEST (test_reader_cpos_tracking),
    TEST (test_reader_unget_basic),
    TEST (test_reader_unget_repeated_cycles),
    TEST (test_reader_unget_restores_position),
    TEST (test_reader_unget_whitespace),
    TEST (test_reader_high_bytes),
    TEST (test_reader_unget_after_eof),
    TEST (test_reader_input_copied),
    TEST (test_reader_independent_readers),
    TEST (test_reader_error_none_on_success),
    TEST (test_reader_error_query_idempotent),
    TEST (test_reader_error_null_reader),
    TEST (test_reader_roundtrip),

    /* FILE tests */
    TEST (test_reader_file_basic),
    TEST (test_reader_file_large),
    TEST (test_reader_file_null_input),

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

  printf ("testing tree library\n"
          "Diff this output against ./tests/outputs/tree_test.expected\n");
  for (size_t i=0; i<ntests; i++) {
    if (tests[i].selected) {
      printf ("[%50s]: ", tests[i].name);
      fflush (stdout);
      int rc = tests[i].fptr ();
      printf ("%10s\n", rc ? "failed" : "passed");
      errcount += rc ? 1 : 0;
      testcount++;
    }
  }
  if (errcount) {
    printf ("FAILED: %i/%zu tests failed\n", errcount, testcount);
  } else {
    printf ("PASSED: %zu tests passed\n", testcount);
  }
  return errcount;
}
