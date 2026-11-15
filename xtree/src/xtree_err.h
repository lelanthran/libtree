
#ifndef H_XTREE_ERR
#define H_XTREE_ERR

enum xtree_errcode_t {
  xtree_errcode_NONE = 0,
  xtree_errcode_UNKNOWN,
  xtree_errcode_EOF,
  xtree_errcode_OOM,
  xtree_errcode_PARAMETER_TYPE,
  xtree_errcode_ATTRIBUTE_NOT_FOUND,
  xtree_errcode_OUT_OF_BOUNDS,
  xtree_errcode_INTERNAL_STATE,
  xtree_errcode_CHILD_NOT_FOUND,
  xtree_errcode_NULL_PARAMETER,
  xtree_errcode_UNEXPECTED_TOKEN,
  xtree_errcode_DEPTH_EXCEEDED,
  xtree_errcode_UNIMPLEMENTED,
  xtree_errcode_UNTERMINATED_STRING,
  xtree_errcode_UNTERMINATED_ECODE,
  xtree_errcode_INVALID_TAGNAME,
  xtree_errcode_MISMATCHED_TAG,
  xtree_errcode_UNCLOSED_ELEMENT,
  xtree_errcode_UNTERMINATED_TAG,
  xtree_errcode_INVALID_ECODE,
  xtree_errcode_UNTERMINATED_COMMENT,
  xtree_errcode_UNTERMINATED_CDATA,
  xtree_errcode_UNTERMINATED_DIRECTIVE,
  xtree_errcode_INVALID_ATTR_NAME,
};

struct xtree_errobj_t {
  int syscode;
  char sysmsg[64];

  enum xtree_errcode_t libcode;
  char libmsg[64];

  char srcfile[64];
  int srcline;

  char *message;
  size_t message_len;
};

#define ERROR(e,c,...)      do { \
  (e)->syscode = errno; \
  strncpy ((e)->sysmsg, strerror (errno), (sizeof (e)->sysmsg) - 1); \
  (e)->sysmsg[(sizeof (e)->sysmsg) - 1] = 0; \
  (e)->libcode = c; \
  strncpy ((e)->libmsg, xtree_errcode_str (c), (sizeof (e)->libmsg) - 1); \
  (e)->libmsg[(sizeof (e)->libmsg) - 1] = 0; \
  strncpy ((e)->srcfile, __FILE__, (sizeof (e)->srcfile) - 1); \
  (e)->srcfile[(sizeof (e)->srcfile) - 1] = 0; \
  (e)->srcline = __LINE__; \
  snprintf ((e)->message, (e)->message_len, __VA_ARGS__); \
} while (0)

#ifdef __cplusplus
extern "C" {
#endif

  // Turn an errorcode into a string
  const char *xtree_errcode_str (enum xtree_errcode_t code);

  // Return true if the error object has any error flags set, else return false.
  bool xtree_errchk (struct xtree_errobj_t const *err);


  // Reset the message buffer to the specified size. Use `0` to free it
  // completely.
  bool xtree_errobj_reset (struct xtree_errobj_t *err, size_t msglen);

  // Print the error object. If `outf` is NULL, `stdout` is used.
  void xtree_errobj_dump (const struct xtree_errobj_t *err, FILE *outf);

#ifdef __cplusplus
};
#endif


#endif


