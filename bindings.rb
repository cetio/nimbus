#!/usr/bin/ruby
# This is no longer used, but I'm keeping it here for reference for generating bindings for D.

Dir.chdir("source/ddcutil/")

system("dstep /usr/include/ddcutil_c_api.h -o internal/api.d")
system("dstep /usr/include/ddcutil_types.h -o internal/types.d")
system("dstep /usr/include/ddcutil_status_codes.h -o internal/status_codes.d")

puts "Generated DStep files for /usr/include/ddcutil*"

path = File.join("internal", "api.d")
if !File.exist?(path)
    puts "Failed to parse ./internal/api.d. Did generation fail?"
    exit
end

# Cannot use api.d until it has types.d imported (for obvious reasons)
File.write(path, "import types;" + File.read(path))
puts "Wrote modified file: #{path}"

path = File.join("internal", "types.d")
if !File.exist?(path)
    puts "Failed to parse ./internal/types.d. Did generation fail?"
    exit
end

lines = File.readlines(path)
stack = []   # stack of open unnamed blocks: {kind, index, indent, line}
to_delete = []   # indices of trailing name lines to delete
changes = []     # records of replacements

lines.each_with_index do |raw_line, idx|
  line = raw_line.chomp
  # normalize indentation measurement: convert tabs to 4 spaces
  indent = line.gsub("\t", "    ")[/\A[ ]*/].size

  # Opening malformed line examples:
  # "    union union (unnamed at ...)"
  # "    struct struct (unnamed at ...)"
  if m = line.match(/^\s*(union|struct)\s+(?:union|struct)\b.*\(unnamed[^\)]*\)\s*$/)
    kind = m[1] # "union" or "struct"
    stack << { kind: kind, index: idx, indent: indent, line: raw_line }
    puts "OPEN  #{kind} at line #{idx} indent=#{indent}: #{line.strip}"
    next
  end

  # Trailing name line examples:
  # "        struct (unnamed at ...) t;"
  # "    union (unnamed at ...) path;"
  if m = line.match(/^\s*(union|struct)\s*\([^)]*\)\s+([A-Za-z_]\w*);/)
    kind = m[1]
    name = m[2]
    puts "TRAIL #{kind} name='#{name}' at line #{idx} indent=#{indent}: #{line.strip}"

    # find the last open of the same kind whose indent is <= current indent
    open_pos = stack.rindex { |e| e[:kind] == kind && e[:indent] <= indent }

    if open_pos
      entry = stack.delete_at(open_pos)
      old_open_line = lines[entry[:index]]
      # preserve leading whitespace for placement
      leading = old_open_line[/\A\s*/] || ""

      # replace the malformed "union union (unnamed ...)" or "struct struct (unnamed ...)"
      # with "union NAME" or "struct NAME", preserving any trailing "{" or other text
      new_open_line = old_open_line.sub(/^\s*(?:union|struct)\s+(?:union|struct)\s*\([^)]*\)/, "#{leading}#{kind} #{name}")

      puts "REPLACE line #{entry[:index]}: #{old_open_line.chomp.strip} -> #{new_open_line.chomp.strip}"

      lines[entry[:index]] = new_open_line
      to_delete << idx
      changes << { open_index: entry[:index], close_index: idx, name: name }
    else
      puts "WARNING: no matching open for trailing #{kind} #{name} at line #{idx}"
    end
  end
end

# Delete trailing lines (do in reverse order to keep indices valid)
to_delete.sort.reverse.each do |i|
  puts "DELETE line #{i}: #{lines[i].chomp}"
  lines.delete_at(i)
end

if changes.empty?
  puts "No changes made."
else
  puts "Applied #{changes.size} change(s):"
  changes.each do |c|
    puts "  open line #{c[:open_index]} <- name '#{c[:name]}' (removed trailing line #{c[:close_index]})"
  end

  # Write result back
  File.write(path, lines.join)
  puts "Wrote modified file: #{path}"
end

puts "If ddcutil/internal fails to compile, this script must be updated!"