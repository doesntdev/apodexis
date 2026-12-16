import com.fasterxml.jackson.core.*;
import com.fasterxml.jackson.databind.*;
import java.io.IOException;
import java.util.*;

public class Validator {
    private static final ObjectMapper json = new ObjectMapper()
        .enable(JsonParser.Feature.STRICT_DUPLICATE_DETECTION)
        .enable(DeserializationFeature.FAIL_ON_TRAILING_TOKENS);

    static void fields(JsonNode node, String... keys) {
        if (!node.isObject()) throw new IllegalArgumentException("type_mismatch");
        for (String key : keys) {
            if (!node.has(key)) throw new IllegalArgumentException("missing_field");
        }
        if (node.size() != keys.length) throw new IllegalArgumentException("extra_field");
    }

    static long integer(JsonNode node) {
        if (!node.isIntegralNumber() || !node.canConvertToLong())
            throw new IllegalArgumentException("numeric_out_of_range");
        return node.longValue();
    }

    static boolean blank(String s) {
        return s.indexOf(0) >= 0 || s.chars().allMatch(c -> c == 32 || c >= 9 && c <= 13);
    }

    static Map<String, Object> invalid(String reason) {
        return Map.of("valid", false, "errors", List.of("decode: " + reason));
    }

    static Map<String, Object> validate(String doc) {
        try {
            JsonNode c = json.readTree(doc);
            if (c == null || c.isMissingNode()) return invalid("invalid_json");
            if (c.isFloatingPointNumber() && !Double.isFinite(c.doubleValue()))
                return invalid("numeric_out_of_range");
            if (doc.contains("\\u") && !java.nio.charset.StandardCharsets.UTF_8.newEncoder().canEncode(c.toString()))
                return invalid("invalid_json");
            fields(c, "name", "environment", "server", "timeout_ms", "retries", "debug");
            JsonNode server = c.get("server");
            fields(server, "host", "port");
            String name = c.get("name").textValue();
            String env = c.get("environment").textValue();
            String host = server.get("host").textValue();
            if (name == null || env == null || host == null || !c.get("debug").isBoolean())
                return invalid("type_mismatch");
            long port = integer(server.get("port"));
            long timeout = integer(c.get("timeout_ms"));
            long retries = integer(c.get("retries"));
            var errors = new ArrayList<String>();
            if (blank(name)) errors.add("name_invalid");
            if (!Set.of("development", "staging", "production").contains(env))
                errors.add("environment_invalid");
            if (blank(host)) errors.add("host_invalid");
            if (port < 1 || port > 65535) errors.add("port_out_of_range");
            if (timeout < 100 || timeout > 300000) errors.add("timeout_out_of_range");
            if (retries < 0 || retries > 10) errors.add("retries_out_of_range");
            if (env.equals("production") && c.get("debug").booleanValue())
                errors.add("production_debug_enabled");
            return Map.of("valid", errors.isEmpty(), "errors", errors);
        } catch (JsonProcessingException e) {
            return invalid(e.getOriginalMessage().startsWith("Duplicate field")
                ? "duplicate_field" : "invalid_json");
        } catch (IllegalArgumentException e) {
            return invalid(e.getMessage());
        }
    }

    public static void main(String[] args) throws IOException {
        String[] docs = json.readValue(System.in, String[].class);
        json.writeValue(System.out, Arrays.stream(docs).map(Validator::validate).toList());
    }
}
