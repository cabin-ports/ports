# Functions over the port versions port-table.sh lists, as one array.

def grown(step):
  unique | . as $before | (. + step | unique) as $after
  | if $after == $before then . else $after | grown(step) end;

# The ports of the input whose manifest is one of $paths.
def listed($paths): map(select(.manifest as $manifest | $paths | index($manifest)));

# The input with every version of each package its ports depend on,
# taken from $all, transitively.
def with_dependencies($all):
  grown((map(.needs[]) | unique) as $needs
    | $all | map(select(.name as $name | $needs | index($name))));

# The input with each port of $all that depends on one of its packages,
# transitively.
def with_dependents($all):
  grown(map(.name) as $names
    | $all | map(select(.needs | any(. as $need | $names | index($need)))));
