#include <stdlib.h>

#include "xtree_util.h"
#include <ctype.h>


unsigned char *xtree_util_strlower (unsigned char *s)
{
  for (size_t i=0; s && s[i]; i++) {
    if (s[i] >= 'A' && s[i] <= 'Z') {
      s[i] = (unsigned char)tolower (s[i]);
    }
  }
  return s;
}
