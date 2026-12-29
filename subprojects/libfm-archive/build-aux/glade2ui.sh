#!/bin/sh
# Strip XML comments and collapse inter-tag whitespace, exactly like the
# autotools .glade.ui: rule did:
#   sed 's/<!--.*-->//' < $< | sed ':a;N;$!ba;s/ *\n *</</g' > $@
set -e
sed 's/<!--.*-->//' < "$1" | sed ':a;N;$!ba;s/ *\n *</</g' > "$2"
