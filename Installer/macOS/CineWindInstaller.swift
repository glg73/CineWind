/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

import AppKit
import CoreText
import SwiftUI

private enum CineWindPalette {
    static let wine = Color(red: 138.0 / 255.0, green: 59.0 / 255.0, blue: 74.0 / 255.0)
    static let cappuccino = Color(red: 216.0 / 255.0, green: 210.0 / 255.0, blue: 203.0 / 255.0)
}

private enum CineWindFont {
    private static let postScriptName = "Manrope-Medium"

    static func register() {
        guard let url = Bundle.main.url(forResource: "Manrope-Variable", withExtension: "ttf") else {
            assertionFailure("Manrope-Variable.ttf is missing from the installer resources.")
            return
        }

        var error: Unmanaged<CFError>?
        CTFontManagerRegisterFontsForURL(url as CFURL, .process, &error)
    }

    static func text(_ size: CGFloat) -> Font {
        Font.custom(postScriptName, size: size)
    }
}

@main
struct CineWindInstallerApp: App {
    @NSApplicationDelegateAdaptor(InstallerAppDelegate.self) private var appDelegate
    @StateObject private var installer = InstallerModel()

    init() {
        CineWindFont.register()
    }

    var body: some Scene {
        WindowGroup("CineWind Installer") {
            InstallerView()
                .environmentObject(installer)
                .frame(minWidth: 640, minHeight: 440)
        }
        .defaultSize(width: 820, height: 820)
        .windowResizability(.contentMinSize)
    }
}

private final class InstallerAppDelegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) {
        DispatchQueue.main.async {
            guard let window = NSApp.windows.first else { return }
            window.setContentSize(NSSize(width: 820, height: 820))
            window.center()
            window.makeKeyAndOrderFront(nil)
        }
    }
}

@MainActor
private final class InstallerModel: ObservableObject {
    @Published var installApplication = true
    @Published var installAU = true
    @Published var installVST3 = true
    @Published var applicationDestination = "/Applications"
    @Published var auDestination = "/Library/Audio/Plug-Ins/Components"
    @Published var vst3Destination = "/Library/Audio/Plug-Ins/VST3"
    @Published var status = "Choose the products and destinations, then install."
    @Published var isInstalling = false

    func chooseDirectory(for destination: Binding<String>) {
        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = false
        panel.canCreateDirectories = true
        panel.directoryURL = URL(fileURLWithPath: (destination.wrappedValue as NSString).expandingTildeInPath)
        if panel.runModal() == .OK, let url = panel.url {
            destination.wrappedValue = url.path
        }
    }

    func install() {
        let selectedCount = [installApplication, installAU, installVST3].filter { $0 }.count
        guard selectedCount > 0 else {
            status = "Choose at least one product to install."
            return
        }

        guard let payloads = Bundle.main.resourceURL?.appendingPathComponent("Payloads") else {
            status = "Installer payloads are unavailable."
            return
        }

        var commands: [String] = []
        var installed: [String] = []

        if installApplication {
            commands.append(copyCommand(from: payloads.appendingPathComponent("CineWind.app"), to: applicationDestination, name: "CineWind.app"))
            installed.append("CineWind.app")
        }
        if installAU {
            commands.append(copyCommand(from: payloads.appendingPathComponent("CineWind.component"), to: auDestination, name: "CineWind.component"))
            installed.append("Audio Unit")
        }
        if installVST3 {
            commands.append(copyCommand(from: payloads.appendingPathComponent("CineWind.vst3"), to: vst3Destination, name: "CineWind.vst3"))
            installed.append("VST3")
        }

        isInstalling = true
        status = "Installing…"
        let shellScript = "set -e\n" + commands.joined(separator: "\n")
        let appleScript = "do shell script " + appleScriptLiteral(shellScript) + " with administrator privileges"
        var error: NSDictionary?
        NSAppleScript(source: appleScript)?.executeAndReturnError(&error)
        isInstalling = false

        if let error {
            status = "Installation failed: \(error[NSAppleScript.errorMessage] as? String ?? "Unknown error")"
        } else {
            status = "Installed: \(installed.joined(separator: ", "))."
        }
    }

    private func copyCommand(from source: URL, to folder: String, name: String) -> String {
        let targetFolder = (folder as NSString).expandingTildeInPath
        let destination = URL(fileURLWithPath: targetFolder).appendingPathComponent(name).path
        return "/bin/mkdir -p \(shellQuote(targetFolder)) && /usr/bin/ditto \(shellQuote(source.path)) \(shellQuote(destination))"
    }

    private func shellQuote(_ value: String) -> String {
        "'" + value.replacingOccurrences(of: "'", with: "'\\''") + "'"
    }

    private func appleScriptLiteral(_ value: String) -> String {
        let escaped = value
            .replacingOccurrences(of: "\\", with: "\\\\")
            .replacingOccurrences(of: "\"", with: "\\\"")
            .replacingOccurrences(of: "\n", with: "\\n")
        return "\"\(escaped)\""
    }
}

private struct InstallerView: View {
    @EnvironmentObject private var installer: InstallerModel

    var body: some View {
        ZStack {
            CineWindPalette.wine.ignoresSafeArea()
            VStack(spacing: 0) {
                header
                Divider().overlay(CineWindPalette.cappuccino.opacity(0.55))
                ScrollView {
                    VStack(alignment: .leading, spacing: 16) {
                        Text("INSTALLATION")
                            .font(CineWindFont.text(13))
                            .foregroundStyle(CineWindPalette.cappuccino)
                        installRow(title: "CineWind APP", subtitle: "Standalone application", enabled: $installer.installApplication, destination: $installer.applicationDestination)
                        installRow(title: "AUDIO UNIT", subtitle: "Logic Pro and AU hosts", enabled: $installer.installAU, destination: $installer.auDestination)
                        installRow(title: "VST3", subtitle: "VST3-compatible hosts", enabled: $installer.installVST3, destination: $installer.vst3Destination)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 30)
                    .padding(.vertical, 20)
                }
                footer
            }
        }
    }

    private var header: some View {
        HStack(alignment: .top) {
            VStack(alignment: .leading, spacing: 10) {
                Text("CineWind")
                    .font(CineWindFont.text(25))
                    .foregroundStyle(CineWindPalette.cappuccino)
                Text("by Gianluigi Antonelli")
                    .font(CineWindFont.text(13))
                    .foregroundStyle(CineWindPalette.cappuccino.opacity(0.9))
                Spacer(minLength: 0)
                Text("MACOS INSTALLER  •  VERSION 1.0.0")
                    .font(CineWindFont.text(11))
                    .foregroundStyle(CineWindPalette.cappuccino.opacity(0.82))
            }
            .frame(height: 104, alignment: .topLeading)
            Spacer()
            InstallerLogo()
                .frame(width: 104, height: 104)
        }
        .padding(.horizontal, 30)
        .padding(.top, 46)
        .padding(.bottom, 22)
    }

    private func installRow(title: String, subtitle: String, enabled: Binding<Bool>, destination: Binding<String>) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .bottom, spacing: 12) {
                Button { enabled.wrappedValue.toggle() } label: {
                    Rectangle()
                        .fill(enabled.wrappedValue ? CineWindPalette.cappuccino : Color.clear)
                        .overlay(Rectangle().stroke(CineWindPalette.cappuccino, lineWidth: 1))
                        .overlay(Image(systemName: "checkmark").font(.system(size: 10, weight: .bold)).foregroundStyle(CineWindPalette.wine).opacity(enabled.wrappedValue ? 1 : 0))
                        .frame(width: 18, height: 18)
                }
                .buttonStyle(.plain)
                Text(title).font(CineWindFont.text(13)).foregroundStyle(CineWindPalette.cappuccino)
                Text(subtitle).font(CineWindFont.text(13)).foregroundStyle(CineWindPalette.cappuccino.opacity(0.76))
                Spacer()
            }
            HStack(spacing: 0) {
                TextField("Destination", text: destination)
                    .textFieldStyle(.plain)
                    .padding(.horizontal, 10)
                    .frame(height: 30)
                    .font(CineWindFont.text(12))
                    .background(CineWindPalette.cappuccino.opacity(enabled.wrappedValue ? 1 : 0.45))
                    .foregroundStyle(CineWindPalette.wine)
                    .disabled(!enabled.wrappedValue)
                Button("CHOOSE") { installer.chooseDirectory(for: destination) }
                    .font(CineWindFont.text(11))
                    .frame(width: 92, height: 30)
                    .foregroundStyle(CineWindPalette.wine)
                    .background(enabled.wrappedValue ? CineWindPalette.cappuccino : CineWindPalette.cappuccino.opacity(0.4))
                    .buttonStyle(.plain)
                    .disabled(!enabled.wrappedValue)
            }
            .overlay(Rectangle().stroke(CineWindPalette.cappuccino.opacity(0.55), lineWidth: 1))
        }
    }

    private var footer: some View {
        HStack {
            Text(installer.status)
                .font(CineWindFont.text(12))
                .foregroundStyle(CineWindPalette.cappuccino.opacity(0.9))
                .lineLimit(2)
            Spacer()
            Button(installer.isInstalling ? "INSTALLING" : "INSTALL") { installer.install() }
                .font(CineWindFont.text(12))
                .frame(width: 140, height: 34)
                .foregroundStyle(CineWindPalette.wine)
                .background(CineWindPalette.cappuccino)
                .buttonStyle(.plain)
                .disabled(installer.isInstalling)
        }
        .padding(.horizontal, 30)
        .padding(.vertical, 18)
        .background(CineWindPalette.wine.opacity(0.7))
    }
}

private struct InstallerLogo: View {
    var body: some View {
        Group {
            if let url = Bundle.main.url(forResource: "CineWind_logo", withExtension: "png"),
               let image = NSImage(contentsOf: url) {
                Image(nsImage: image).resizable().scaledToFit()
            } else {
                Text("CineWind").foregroundStyle(CineWindPalette.cappuccino)
            }
        }
    }
}
