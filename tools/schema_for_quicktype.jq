# What the generator is told besides the schema.

# Fields keep the order of the schema; quicktype would sort them by name.
walk(
  if type == "object" and (.properties | type) == "object"
  then .quicktypePropertyOrder = (.properties | keys_unsorted)
  else . end
)
| {"$schema", "$defs"}

# Better names than those that quicktype makes up.
| .["$defs"].ErrorData.properties.kind.title = "ErrorKind"
| .["$defs"].Option.properties.default.title = "OptionValue"
| .["$defs"].SetOptionsParams.properties.options.additionalProperties.title = "OptionValue"
| .["$defs"].Option.properties.min.title = "Number"
| .["$defs"].Option.properties.max.title = "Number"

# What a program sees of a progress: it has the search already, and needs no id.
| .["$defs"].Progress = (
    .["$defs"].ProgressParams
    | .title = "Progress"
    | del(.properties.search, .required)
    | .quicktypePropertyOrder -= ["search"]
  )

# No types for what carries nothing.
| del(.["$defs"][
    "PingParams", "PingResult", "SetOptionsResult", "PonderHitResult",
    "ProgressParams"
  ])
