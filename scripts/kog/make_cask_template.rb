# Written by scripts/kog/make_cask.py of KoG-teeworlds/kog-client from the signed manifest. Do not edit.
cask "@TOKEN@" do
  version "@VERSION@"
  sha256 "@SHA256@"

  url "@URL@"
  name "KoG Client"
  desc "@DESC@"
  homepage "https://client.kog.tw/"

  livecheck do
    skip "Written by the release workflow from the signed manifest"
  end

  conflicts_with cask: [@CONFLICTS@]
  depends_on arch: :arm64
  depends_on :macos

  app "KoG-Client.app"

  zap trash: "~/Library/Application Support/KoG-Client"

  caveats <<~EOS
    @NOTARISATION@ macOS blocks the first start:
    open System Settings > Privacy & Security and choose "Open Anyway" for KoG-Client.
    Settings stay in ~/Library/Application Support/KoG-Client; "brew uninstall --zap" deletes them.
  EOS
end
