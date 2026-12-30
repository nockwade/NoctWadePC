cask "noctwade" do
  arch arm: "arm64", intel: "amd64"

  version "@VERSION@"
  sha256 arm:   "@SHA256_ARM64@",
         intel: "@SHA256_AMD64@"

  url "https://github.com/nockwade/NoctWadePC/releases/download/#{version}/NoctWadePC-#{version}-macos-#{arch}.zip"
  name "NoctWadePC"
  desc "Cross-platform GUI proxy utility powered by sing-box"
  homepage "https://github.com/nockwade/NoctWadePC"

  # The app needs macOS 14.4 (Qt 6.12); Homebrew has no minor-version floor, and LSMinimumSystemVersion refuses 14.0-14.3.
  depends_on macos: :sonoma

  app "NoctWadePC/NoctWadePC.app"

  zap trash: "~/Library/Preferences/NoctWadePC"
end
