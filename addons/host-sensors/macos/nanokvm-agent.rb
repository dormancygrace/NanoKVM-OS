class NanokvmAgent < Formula
  desc "Clipboard, files, terminal and sensors of this Mac for its NanoKVM"
  homepage "https://github.com/dormancygrace/NanoKVM-OS/blob/main/docs/COMPUTER-AGENT.md"
  url "@URL@"
  sha256 "@SHA256@"
  license "MIT"

  depends_on :macos

  def install
    bin.install "nanokvm-agent"
    doc.install "THIRD-PARTY.txt"
  end

  def caveats
    <<~EOS
      When the NanoKVM connects, a window asks whether to allow it. What it may
      use is chosen on its page: Settings > Computer > NanoKVM OS Agent.
      After an upgrade, start the new version:
        brew services restart nanokvm-agent
    EOS
  end

  service do
    run [opt_bin/"nanokvm-agent", "--run"]
    keep_alive successful_exit: false
    process_type :interactive
    log_path var/"log/nanokvm-agent.log"
    error_log_path var/"log/nanokvm-agent.log"
  end

  test do
    assert_equal version.to_s, shell_output("#{bin}/nanokvm-agent --version").strip
  end
end
