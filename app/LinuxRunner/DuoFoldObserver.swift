import SwiftUI
import UIKit

/// Hosts a UIKit graphical controller and forwards iPhone Duo fold geometry
/// and hinge state on iOS 27.1+. On older iOS releases it passes through
/// directly to `NativeController`.
struct DuoFoldObservedController: View {
    let controller: UIViewController

    var body: some View {
        if #available(iOS 27.1, *) {
            DuoFoldReaderView(controller: controller)
        } else {
            NativeController(controller: controller)
                .ignoresSafeArea(.container, edges: .all)
        }
    }
}

@available(iOS 27.1, *)
private struct DuoFoldSnapshot: Equatable {
    let active: Bool
    let division: CGRect
    let hingeOpen: Bool
    let verticalEdge: Int
    let containerWidth: Int
    let containerHeight: Int
}

@available(iOS 27.1, *)
private struct DuoFoldReaderView: View {
    let controller: UIViewController

    @Environment(\.toolbarVerticalEdge) private var verticalEdge
    @State private var foldRevision = 0
    @State private var hingeOpen = false
    @State private var hingeStatus: DeviceHinge.Status?
    @State private var isDuoLaptopActive = false

    var body: some View {
        NativeController(controller: controller)
            .ignoresSafeArea(.container, edges: .all)
            .ignoresSafeArea(.keyboard, edges: isDuoLaptopActive ? .all : [])
            .background {
                GeometryReader { proxy in
                    let _ = foldRevision
                    let division = Self.laptopDivision(in: proxy)
                    let snapshot = DuoFoldSnapshot(
                        active: division != nil,
                        division: division ?? .zero,
                        hingeOpen: hingeOpen,
                        verticalEdge: Self.edgeCode(verticalEdge),
                        containerWidth: proxy.size.width.isFinite ? Int(proxy.size.width.rounded()) : 0,
                        containerHeight: proxy.size.height.isFinite ? Int(proxy.size.height.rounded()) : 0
                    )
                    Color.clear
                        .onChange(of: snapshot, initial: true) { prev, next in
                            isDuoLaptopActive = Self.deliver(next, previous: prev, to: controller)
                        }
                }
                .ignoresSafeArea(.all)
            }
            .onReceive(NotificationCenter.default.publisher(
                for: Notification.Name("LRGUIDuoLaptopActiveDidChangeNotification"),
                object: Self.guiController(from: controller)
            )) { _ in
                isDuoLaptopActive = Self.guiController(from: controller)?.duoLaptopActive ?? false
            }
            .onHingeChange { _, new in
                guard let hinge = new.hinge, hinge.status != hingeStatus else { return }
                hingeStatus = hinge.status
                hingeOpen = hinge.status != .closed
                foldRevision &+= 1
            }
    }

    private static func laptopDivision(in proxy: GeometryProxy) -> CGRect? {
        for fold in proxy.reservedRegions(kind: .division) where fold.isActive {
            let frame = fold.frame
            let candidate = lr_rect(
                x: Double(frame.origin.x),
                y: Double(frame.origin.y),
                w: Double(frame.size.width),
                h: Double(frame.size.height)
            )
            if lr_duo_is_laptop_fold(Double(proxy.size.width), Double(proxy.size.height), true, candidate) {
                return frame
            }
        }
        return nil
    }

    private static func edgeCode(_ edge: HorizontalEdge?) -> Int {
        if edge == .leading { return 1 }
        if edge == .trailing { return 2 }
        return 0
    }

    private static func guiController(from controller: UIViewController) -> LRGUIViewController? {
        if let direct = controller as? LRGUIViewController {
            return direct
        } else if let nav = controller as? UINavigationController {
            return nav.viewControllers.first as? LRGUIViewController
        } else {
            return nil
        }
    }

    private static func deliver(_ snapshot: DuoFoldSnapshot, previous: DuoFoldSnapshot, to controller: UIViewController) -> Bool {
        guard let gui = guiController(from: controller) else { return false }
        let active = gui.updateDuoFoldActive(
            snapshot.active,
            divisionRect: snapshot.division,
            hingeOpen: snapshot.hingeOpen,
            verticalEdge: snapshot.verticalEdge
        )
        if snapshot.containerWidth != previous.containerWidth ||
            snapshot.containerHeight != previous.containerHeight {
            gui.duoContainerSizeDidChange(CGSize(width: snapshot.containerWidth, height: snapshot.containerHeight))
        }
        return active
    }
}
