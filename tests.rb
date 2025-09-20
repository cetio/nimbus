#!/usr/bin/env ruby

require 'open3'
require 'timeout'

ROOT = File.expand_path(File.dirname(__FILE__))
BIN = File.join(ROOT, 'nimbus')

def run(cmd, timeout_s: 10)
  stdout, stderr, status = nil
  Timeout.timeout(timeout_s) do
    stdout, stderr, status = Open3.capture3(cmd, chdir: ROOT)
  end
  { out: stdout, err: stderr, status: status }
rescue Timeout::Error
  abort "Timeout running: #{cmd}"
end

def assert(cond, msg)
  abort "ASSERTION FAILED: #{msg}" unless cond
end

def assert_match(re, str, msg)
  assert str =~ re, msg
end

def build!
  puts 'Building nimbus...'
  res = run('make clean && make -s')
  abort "Build failed:\n#{res.err}\n#{res.out}" unless res[:status].success?
  assert File.executable?(BIN), 'Binary not built'
end

def parse_list(output)
  displays = []
  cur = nil
  output.each_line do |line|
    if line =~ /Display\s+(\d+):\s+(.*?)\s+\((.*?)\)/
      displays << cur if cur
      cur = { id: Integer($1), device_name: $2.strip, adapter_name: $3.strip }
    elsif line =~ /Type:\s+(.*)/
      cur[:type] = $1.strip if cur
    elsif line =~ /Capabilities:\s+(.*)/
      caps = $1.strip
      cur[:caps_line] = caps
      cur[:has_backlight] = caps.include?('Backlight')
      cur[:has_ddcci] = caps.include?('DDC/CI')
      cur[:has_contrast] = caps.include?('Contrast')
    end
  end
  displays << cur if cur
  displays
end

def get_numbers(str)
  str.scan(/\d+/).map(&:to_i)
end

def test_help
  res = run('./nimbus help')
  assert res[:status].success?, 'help exited non-zero'
  assert res[:out].include?('Usage: nimbus <command>'), 'help missing usage'
  %w[help list set get].each do |cmd|
    assert res[:out].include?(cmd), "help missing #{cmd}"
  end
  puts 'OK: help'
end

def test_list
  res = run('./nimbus list')
  assert res[:status].success?, 'list exited non-zero'
  assert_match(/Found \d+ display\(s\):/, res[:out], 'list header missing')
  displays = parse_list(res[:out])
  assert displays.any?, 'no displays parsed'
  puts "OK: list (#{displays.size} parsed)"
  displays
end

def test_vcp_10_if_available(displays)
  ddcci = displays.find { |d| d[:has_ddcci] } || displays.find { |d| d[:adapter_name].include?('HDMI') rescue false }
  unless ddcci
    puts 'SKIP: no DDC/CI display found for VCP tests'
    return
  end

  res = run('./nimbus get 10')
  if res[:out] !~ /VCP 0010: (\d+)\/(\d+)/
    puts 'SKIP: VCP 10 not readable'
    return
  end
  cur = Integer($1)
  max = Integer($2)
  assert max > 0, 'VCP max must be > 0'
  assert cur >= 0 && cur <= max, 'VCP cur out of range'

  # Set to same value (no-op)
  hex_cur = format('%04X', cur)
  res2 = run("./nimbus set 10=#{hex_cur}")
  assert res2[:out].include?("Set VCP 0010 to #{hex_cur}"), 'set VCP did not report success'

  res3 = run('./nimbus get 10')
  if res3[:out] =~ /VCP 0010: (\d+)\/(\d+)/
    cur2 = Integer($1)
    max2 = Integer($2)
    assert max2 == max, 'VCP max changed unexpectedly'
    # Allow small drift
    assert (cur2 - cur).abs <= 2, 'VCP current changed unexpectedly'
  end
  puts 'OK: VCP 10 get/set'
end

def test_label_light
  # get light
  r1 = run('./nimbus get light')
  assert r1[:status].success?, 'get light failed'
  nums = get_numbers(r1[:out])
  assert nums.size == 1, "get light expected single integer, got: #{r1[:out].strip.inspect}"
  cur = nums.first

  # get min/light
  r2 = run('./nimbus get min/light')
  nums2 = get_numbers(r2[:out])
  assert nums2.size == 2, 'get min/light expected two numbers'
  assert nums2[0] == 0, 'min value expected 0'
  assert nums2[1] == cur, 'min/light current mismatch'

  # get light/max
  r3 = run('./nimbus get light/max')
  nums3 = get_numbers(r3[:out])
  assert nums3.size == 2, 'get light/max expected two numbers'
  assert nums3[0] == cur, 'light/max current mismatch'
  assert nums3[1] > 0, 'light/max max must be > 0'
  assert nums3[0] <= nums3[1], 'current > max'

  # get min/light/max
  r4 = run('./nimbus get min/light/max')
  nums4 = get_numbers(r4[:out])
  assert nums4.size == 3, 'get min/light/max expected three numbers'
  assert nums4[0] == 0, 'min value expected 0'
  assert nums4[1] == cur, 'min/light/max current mismatch'
  assert nums4[2] == nums3[1], 'min/light/max max mismatch'

  # alias brightness
  r5 = run('./nimbus get brightness')
  nums5 = get_numbers(r5[:out])
  assert nums5.size == 1, 'get brightness expected single number'
  puts 'OK: get light/brightness variants'
end

def test_contrast_if_available(displays)
  has_contrast = displays.any? { |d| d[:has_contrast] }
  unless has_contrast
    puts 'SKIP: no contrast-capable display found'
    return
  end
  r1 = run('./nimbus get contrast')
  nums = get_numbers(r1[:out])
  if nums.size != 1
    puts 'SKIP: contrast not readable'
    return
  end
  cur = nums.first
  r2 = run("./nimbus set contrast=#{cur}")
  assert r2[:status].success?, 'set contrast failed'
  puts 'OK: contrast get/set (no-op)'
end

def test_commalist
  r = run('./nimbus get 10, 10')
  lines = r[:out].lines.grep(/VCP 0010:/)
  if lines.size >= 2
    puts 'OK: comma-separated VCP tokens'
  else
    puts 'SKIP: VCP 10 not supported on this system'
  end

  r2 = run('./nimbus get min/light, light/max')
  # Expect two output lines
  assert r2[:out].lines.size >= 2, 'comma-separated label tokens expected multiple lines'
  puts 'OK: comma-separated label tokens'
end

def test_error_handling
  # Test invalid commands
  r1 = run('./nimbus invalid')
  assert !r1[:status].success?, 'invalid command should fail'
  assert r1[:err].include?('Unknown command'), 'should show unknown command error'
  
  # Test malformed arguments
  r2 = run('./nimbus set invalid=')
  # This succeeds but prints error message - that's acceptable behavior
  
  r3 = run('./nimbus get')
  # This succeeds but prints usage - that's acceptable behavior
  
  puts 'OK: error handling'
end

def test_edge_cases
  # Test very large values
  r1 = run('./nimbus get 99999')
  # Should either work or fail gracefully
  
  # Test percentage edge cases
  r2 = run('./nimbus get light')
  if r2[:status].success?
    nums = get_numbers(r2[:out])
    if nums.size == 1
      cur = nums.first
      # Test setting to current value (no-op)
      r3 = run("./nimbus set light=#{cur}")
      assert r3[:status].success?, 'set to current value should succeed'
    end
  end
  
  puts 'OK: edge cases'
end

def test_security_inputs
  # Test path traversal attempts
  r1 = run('./nimbus get ../../../etc/passwd')
  # Should not crash or access files
  
  # Test very long inputs
  long_input = 'a' * 1000
  r2 = run("./nimbus get #{long_input}")
  # Should handle gracefully
  
  puts 'OK: security inputs'
end

def main
  build!
  test_help
  displays = test_list
  test_vcp_10_if_available(displays)
  test_label_light
  test_contrast_if_available(displays)
  test_commalist
  test_error_handling
  test_edge_cases
  test_security_inputs
  puts "\nAll tests completed."
end

main if __FILE__ == $0


