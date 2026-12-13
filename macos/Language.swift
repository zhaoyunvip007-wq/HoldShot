import Foundation

func tr(_ chinese: String, _ english: String) -> String {
    UserDefaults.standard.bool(forKey: "english") ? english : chinese
}
