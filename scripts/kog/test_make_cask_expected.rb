# Written by scripts/kog/make_cask.py of KoG-teeworlds/kog-client from the signed manifest. Do not edit.
cask "kog-client@canary" do
  version "0.1.0-canary.56"
  sha256 "aed77185a3a23c20096bcb6dad9ab5276823986fe1fbcabb74ceb60b025bd083"

  url "https://github.com/KoG-teeworlds/kog-client/releases/download/canary-#{version.split(".").last}/KoG-Client-macOS.dmg"
  name "KoG Client"
  desc "Unstable canary build of the KoG Teeworlds client"
  homepage "https://client.kog.tw/"

  livecheck do
    skip "Written by the release workflow from the signed manifest"
  end

  conflicts_with cask: ["kog-client", "kog-client@dev"]
  depends_on arch: :arm64
  depends_on :macos

  app "KoG-Client.app"

  zap trash: "~/Library/Application Support/KoG-Client"

  caveats <<~EOS
    This is an unstable build and it is not notarised by Apple, so macOS blocks the first start:
    open System Settings > Privacy & Security and choose "Open Anyway" for KoG-Client.
    Settings stay in ~/Library/Application Support/KoG-Client; "brew uninstall --zap" deletes them.
  EOS
end
