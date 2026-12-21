class Goose < Formula
  desc "A Cargo-inspired package manager and build tool for C"
  homepage "https://github.com/wess/goose"
  url "https://github.com/wess/goose/archive/v0.2.0.tar.gz"
  sha256 "5e009f1e1eadfa0618b75422f662113b829756a84e1734029c638e1deee99847"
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
