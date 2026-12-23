class Goose < Formula
  desc "A Cargo-inspired package manager and build tool for C"
  homepage "https://github.com/wess/goose"
  url "https://github.com/wess/goose/archive/v0.3.0.tar.gz"
  sha256 "789f2374ff8fd866b4c721cbbb5aadd5bc1faa8f2374daa09b3327e00cdaa117"
  license "MIT"

  def install
    system "make", "clean"
    system "make"
    system "make", "install", "PREFIX=#{prefix}"
  end

  test do
    assert_match version.to_s, shell_output("#{bin}/goose --version")
  end
end
