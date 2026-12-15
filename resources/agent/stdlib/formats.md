## formats

Pass types unquoted. json_decode_fields ignores extras. JSON Pointer: ~ becomes ~0, / becomes ~1. Decode selected JSON text. XML subset; flat YAML maps. json_decode requires exact fields; projection still requires declared fields recursively. XML returns a tree with name, attributes, text, children; no DTD.

```text
(json_decode T str) -> result T str
(json_encode T) -> str
(json_decode_fields T str) -> result T str
(xml_decode str) -> result str str  ; bounded XML tree encoded as compact JSON
(yaml_decode str) -> result str str  ; bounded flat YAML mapping encoded as compact JSON
(xml_escape str) -> str  ; XML text and attribute escaping
(xml_unescape str) -> result str str  ; decode five predefined XML entities
(json_pointer str pointer:str) -> result str str  ; RFC 6901 query returning compact JSON
(yaml_quote str) -> str  ; quote text as a YAML string scalar
(xml_valid str) -> bool  ; XML subset validity check
(yaml_valid str) -> bool  ; supported YAML subset validity check
(json_pointer_exists str pointer:str) -> bool  ; true iff selection succeeds
(xml_text_decode str) -> result str str  ; predefined XML entity decoding
(xml_name str) -> result str str  ; validate and return an XML name token
(yaml_parse str) -> result str str  ; parse supported flat YAML mapping
(xml_attribute_escape str) -> str  ; escape XML attribute text
(xml_entity_decode str) -> result str str  ; decode predefined entities only
(json_pointer_get str pointer:str) -> result str str  ; RFC 6901 query
(utf8_valid str) -> bool  ; validate UTF-8 bytes
(format_bytes str) -> i64  ; UTF-8 byte length
(format_input_fits str) -> bool  ; check parser byte limit
(yaml_text_escape str) -> str  ; quote text as a YAML string scalar
(yaml_decode_compact str) -> result str str  ; supported flat YAML mapping to JSON
```

Types and argument labels describe positions, not named arguments. Call with values as in the core guide.

Examples:
```text
(json_decode [Point] text)
(json_decode_fields Row text)
(json_pointer document "/items/0")
```

json_pointer, json_pointer_get, json_pointer_exists: See apodexis://stdlib/text for str_starts_with, str_split.
